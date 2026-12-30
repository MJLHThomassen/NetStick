import { createHash } from "node:crypto";
import type { DatabaseSync } from "node:sqlite";
import { cleanCode, newCode, newToken, sha256, showCode } from "./auth.ts";
import { transaction } from "./db.ts";
import { HttpError } from "./errors.ts";
import type { Folder, Library, LibraryFile } from "./library.ts";
import { cleanBasePath, cleanName, nameKey, pathProblem } from "./names.ts";

const PAIR_MS = 15 * 60 * 1000;

interface StickRow {
  id: number;
  name: string;
  base_path: string;
  root: number;
  mirror: number;
  pair_expires_at: number | null;
  token_hash: string | null;
  board: string | null;
  firmware: string | null;
  last_seen_at: number | null;
  synced_revision: string | null;
  synced_at: number | null;
  total_bytes: number | null;
  free_bytes: number | null;
  error: string | null;
  own_files: string | null;
  own_count: number | null;
  own_at: number | null;
}

/** A file on a stick that NetStick didn't put there. */
export interface OwnFile {
  path: string;
  size: number;
}

export interface ManifestFile {
  path: string;
  size: number;
  sha256: string;
}

export interface Manifest {
  /** Hash of the file list. */
  revision: string;
  files: ManifestFile[];
  /** Assigned files that don't fit on a stick. */
  skipped: { path: string; reason: string }[];
}

/**
 * What is on a stick. `root` stands for all files that are not in a folder.
 * With `mirror` everything is on the stick, and the rest is kept for when it is turned off.
 */
interface Assigned {
  mirror: boolean;
  root: boolean;
  folderIds: number[];
  fileIds: number[];
}

export class Sticks {
  #db: DatabaseSync;
  #library: Library;
  #pollSeconds: number;

  constructor(db: DatabaseSync, library: Library, pollSeconds: number) {
    this.#db = db;
    this.#library = library;
    this.#pollSeconds = pollSeconds;
  }

  #row(id: number): StickRow {
    const row = this.#db.prepare("SELECT * FROM sticks WHERE id = ? AND deleted_at IS NULL").get(id);
    if (!row) throw new HttpError(404, "This stick doesn't exist anymore.");
    return row as unknown as StickRow;
  }

  #assigned(row: StickRow): Assigned {
    return {
      mirror: row.mirror === 1,
      root: row.root === 1,
      folderIds: this.#db
        .prepare("SELECT id FROM stick_folders JOIN folders ON id = folder_id WHERE stick_id = ? AND trash_id IS NULL ORDER BY id")
        .all(row.id)
        .map((item) => Number(item.id)),
      fileIds: this.#db
        .prepare("SELECT id FROM stick_files JOIN files ON id = file_id WHERE stick_id = ? AND trash_id IS NULL ORDER BY id")
        .all(row.id)
        .map((item) => Number(item.id)),
    };
  }

  list() {
    const library = { folders: this.#library.folders(), files: this.#library.files() };
    const rows = this.#db.prepare("SELECT * FROM sticks WHERE deleted_at IS NULL ORDER BY id").all() as unknown as StickRow[];
    return rows.map((row) => this.#describe(row, library));
  }

  get(id: number) {
    return this.#describe(this.#row(id), { folders: this.#library.folders(), files: this.#library.files() });
  }

  #describe(row: StickRow, library: { folders: Folder[]; files: LibraryFile[] }) {
    const assigned = this.#assigned(row);
    const manifest = buildManifest(row.base_path, assigned, library);
    return {
      id: row.id,
      name: row.name,
      basePath: row.base_path,
      paired: row.token_hash !== null,
      /** True while the last pairing code can still be used. */
      pairing: row.pair_expires_at !== null && row.pair_expires_at > Date.now(),
      // Allow two missed syncs, because Wi-Fi can drop out.
      online: row.last_seen_at !== null && Date.now() - row.last_seen_at < this.#pollSeconds * 3000,
      board: row.board,
      firmware: row.firmware,
      lastSeenAt: row.last_seen_at,
      upToDate: row.synced_revision === manifest.revision,
      syncedAt: row.synced_at,
      totalBytes: row.total_bytes,
      freeBytes: row.free_bytes,
      error: row.error,
      ...assigned,
      fileCount: manifest.files.length,
      fileBytes: manifest.files.reduce((sum, file) => sum + file.size, 0),
      skipped: manifest.skipped,
      /** Files on the stick that NetStick didn't put there, or null if the stick never sent them. */
      ownFiles: row.own_at === null ? null : { count: row.own_count, at: row.own_at },
    };
  }

  create(name: unknown) {
    const { lastInsertRowid } = this.#db.prepare("INSERT INTO sticks (name) VALUES (?)").run(cleanName(name));
    return { stick: this.get(Number(lastInsertRowid)), ...this.newPairCode(Number(lastInsertRowid)) };
  }

  update(id: number, change: { name?: unknown; basePath?: unknown; mirror?: unknown }) {
    const row = this.#row(id);
    this.#db
      .prepare("UPDATE sticks SET name = ?, base_path = ?, mirror = ? WHERE id = ?")
      .run(
        change.name === undefined ? row.name : cleanName(change.name),
        change.basePath === undefined ? row.base_path : cleanBasePath(change.basePath),
        change.mirror === undefined ? row.mirror : change.mirror === true ? 1 : 0,
        id,
      );
    return this.get(id);
  }

  /** Remove a stick. It can be restored until it is deleted for good. */
  remove(id: number): void {
    this.#row(id);
    this.#db.prepare("UPDATE sticks SET deleted_at = ? WHERE id = ?").run(Date.now(), id);
  }

  restore(id: number) {
    this.#db.prepare("UPDATE sticks SET deleted_at = NULL WHERE id = ?").run(id);
    return this.get(id);
  }

  /** Delete the sticks for good that were removed before this time. */
  emptyTrash(before: number): void {
    this.#db.prepare("DELETE FROM sticks WHERE deleted_at < ?").run(before);
  }

  assign(id: number, kind: "folder" | "file", itemId: number, on: boolean) {
    this.#row(id);
    if (kind === "folder") this.#library.folder(itemId);
    else this.#library.file(itemId);
    this.#db
      .prepare(
        on
          ? `INSERT OR IGNORE INTO stick_${kind}s (stick_id, ${kind}_id) VALUES (?, ?)`
          : `DELETE FROM stick_${kind}s WHERE stick_id = ? AND ${kind}_id = ?`,
      )
      .run(id, itemId);
    return this.get(id);
  }

  /** Replace everything that was chosen for a stick. Items that are in the trash stay chosen. */
  choose(id: number, contents: { root: boolean; folderIds: number[]; fileIds: number[] }) {
    this.#row(id);
    transaction(this.#db, () => {
      this.#db.prepare("UPDATE sticks SET root = ? WHERE id = ?").run(contents.root ? 1 : 0, id);
      for (const [kind, ids] of [["folder", contents.folderIds], ["file", contents.fileIds]] as const) {
        this.#db
          .prepare(
            `DELETE FROM stick_${kind}s WHERE stick_id = ?
             AND ${kind}_id IN (SELECT id FROM ${kind}s WHERE trash_id IS NULL)`,
          )
          .run(id);
        const add = this.#db.prepare(
          `INSERT OR IGNORE INTO stick_${kind}s (stick_id, ${kind}_id) SELECT ?, id FROM ${kind}s WHERE id = ? AND trash_id IS NULL`,
        );
        for (const itemId of ids) add.run(id, itemId);
      }
    });
    return this.get(id);
  }

  /** Choose if the files that are not in a folder go on this stick. */
  assignRoot(id: number, on: boolean) {
    this.#row(id);
    this.#db.prepare("UPDATE sticks SET root = ? WHERE id = ?").run(on ? 1 : 0, id);
    return this.get(id);
  }

  /** Create a new pairing code. The old pairing works until the new code is used. */
  newPairCode(id: number): { pairCode: string; pairExpiresAt: number } {
    this.#row(id);
    const code = newCode();
    const expires = Date.now() + PAIR_MS;
    this.#db
      .prepare("UPDATE sticks SET pair_code_hash = ?, pair_expires_at = ? WHERE id = ?")
      .run(sha256(code), expires, id);
    return { pairCode: showCode(code), pairExpiresAt: expires };
  }

  /**
   * Pair a stick with a pairing code.
   * @returns The token and name of the stick, or null if the code is wrong or expired
   */
  pair(code: unknown, about: { board?: string; firmware?: string }): { token: string; name: string } | null {
    const row = this.#db
      .prepare("SELECT id, name FROM sticks WHERE pair_code_hash = ? AND pair_expires_at > ? AND deleted_at IS NULL")
      .get(sha256(cleanCode(code)), Date.now());
    if (!row) return null;
    const token = newToken();
    this.#db
      .prepare(
        `UPDATE sticks SET token_hash = ?, pair_code_hash = NULL, pair_expires_at = NULL, board = ?, firmware = ?,
         last_seen_at = ?, synced_revision = NULL, synced_at = NULL, total_bytes = NULL, free_bytes = NULL, error = NULL,
         own_files = NULL, own_count = NULL, own_at = NULL
         WHERE id = ?`,
      )
      .run(sha256(token), about.board ?? null, about.firmware ?? null, Date.now(), Number(row.id));
    return { token, name: String(row.name) };
  }

  /**
   * Find the stick for a token and update when it was last seen.
   * @returns The stick id, or null if the token is unknown
   */
  authenticate(token: string): number | null {
    const row = this.#db
      .prepare("UPDATE sticks SET last_seen_at = ? WHERE token_hash = ? AND deleted_at IS NULL RETURNING id")
      .get(Date.now(), sha256(token));
    return row ? Number(row.id) : null;
  }

  /** Save the list of files on a stick that NetStick didn't put there. */
  reportOwnFiles(id: number, files: OwnFile[], more: number): void {
    this.#db
      .prepare("UPDATE sticks SET own_files = ?, own_count = ?, own_at = ? WHERE id = ?")
      .run(JSON.stringify(files), files.length + more, Date.now(), id);
  }

  /** Get the files on a stick that NetStick didn't put there. `blocks` is true if a chosen file has the same name. */
  ownFiles(id: number): { files: (OwnFile & { blocks: boolean })[]; count: number } {
    const row = this.#row(id);
    const chosen = new Set(this.manifest(id).files.map((file) => nameKey(file.path)));
    const files = JSON.parse(row.own_files ?? "[]") as OwnFile[];
    return { files: files.map((file) => ({ ...file, blocks: chosen.has(nameKey(file.path)) })), count: row.own_count ?? 0 };
  }

  manifest(id: number): Manifest {
    const library = { folders: this.#library.folders(), files: this.#library.files() };
    const row = this.#row(id);
    return buildManifest(row.base_path, this.#assigned(row), library);
  }

  report(
    id: number,
    status: { revision: string | null; totalBytes: number | null; freeBytes: number | null; error: string | null; firmware: string | null },
  ): void {
    this.#db
      .prepare("UPDATE sticks SET total_bytes = ?, free_bytes = ?, error = ?, firmware = ifnull(?, firmware) WHERE id = ?")
      .run(status.totalBytes, status.freeBytes, status.error, status.firmware, id);
    if (status.revision) {
      this.#db
        .prepare("UPDATE sticks SET synced_revision = ?, synced_at = ? WHERE id = ?")
        .run(status.revision, Date.now(), id);
    }
  }
}

/** Create the list of files that belong on a stick. They have the same folders as in the library. */
export function buildManifest(
  basePath: string,
  assigned: Assigned,
  library: { folders: Folder[]; files: LibraryFile[] },
): Manifest {
  const folders = new Map(library.folders.map((folder) => [folder.id, folder]));
  const chosenFolders = new Set(assigned.folderIds);
  const chosenFiles = new Set(assigned.fileIds);
  const start = { path: basePath ? `${basePath}/` : "", chosen: assigned.mirror };

  const known = new Map<number, typeof start>();
  /** Get the path of a folder, and if it is on the stick itself or through a parent. */
  const place = (folderId: number | null): typeof start => {
    const folder = folderId === null ? undefined : folders.get(folderId);
    if (!folder) return start;
    let found = known.get(folder.id);
    if (!found) {
      const parent = place(folder.parentId);
      found = { path: `${parent.path}${folder.name}/`, chosen: parent.chosen || chosenFolders.has(folder.id) };
      known.set(folder.id, found);
    }
    return found;
  };

  const files: ManifestFile[] = [];
  const skipped: Manifest["skipped"] = [];
  for (const file of library.files) {
    const folder = place(file.folderId);
    if (!folder.chosen && !chosenFiles.has(file.id) && !(assigned.root && file.folderId === null)) continue;
    const path = folder.path + file.name;
    const reason = pathProblem(path);
    if (reason) skipped.push({ path, reason });
    else files.push({ path, size: file.size, sha256: file.sha256 });
  }

  files.sort((a, b) => (a.path < b.path ? -1 : a.path > b.path ? 1 : 0));
  const revision = createHash("sha256").update(JSON.stringify(files)).digest("hex").slice(0, 32);
  return { revision, files, skipped };
}
