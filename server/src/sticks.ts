import { createHash } from "node:crypto";
import type { DatabaseSync } from "node:sqlite";
import { cleanCode, newCode, newToken, sha256, showCode } from "./auth.ts";
import { HttpError } from "./errors.ts";
import type { Folder, Library, LibraryFile } from "./library.ts";
import { cleanBasePath, cleanName, nameKey, numberedName, pathProblem } from "./names.ts";

const PAIR_MS = 15 * 60 * 1000;

interface StickRow {
  id: number;
  name: string;
  base_path: string;
  root: number;
  token_hash: string | null;
  board: string | null;
  firmware: string | null;
  last_seen_at: number | null;
  synced_revision: string | null;
  synced_at: number | null;
  total_bytes: number | null;
  free_bytes: number | null;
  error: string | null;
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

/** What is on a stick. `root` stands for all files that are not in a folder. */
interface Assigned {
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
    const row = this.#db.prepare("SELECT * FROM sticks WHERE id = ?").get(id);
    if (!row) throw new HttpError(404, "This stick doesn't exist anymore.");
    return row as unknown as StickRow;
  }

  #assigned(row: StickRow): Assigned {
    return {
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
    const rows = this.#db.prepare("SELECT * FROM sticks ORDER BY id").all() as unknown as StickRow[];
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
    };
  }

  create(name: unknown) {
    const { lastInsertRowid } = this.#db.prepare("INSERT INTO sticks (name) VALUES (?)").run(cleanName(name));
    return { stick: this.get(Number(lastInsertRowid)), ...this.newPairCode(Number(lastInsertRowid)) };
  }

  update(id: number, change: { name?: unknown; basePath?: unknown }) {
    const row = this.#row(id);
    this.#db
      .prepare("UPDATE sticks SET name = ?, base_path = ? WHERE id = ?")
      .run(
        change.name === undefined ? row.name : cleanName(change.name),
        change.basePath === undefined ? row.base_path : cleanBasePath(change.basePath),
        id,
      );
    return this.get(id);
  }

  remove(id: number): void {
    this.#row(id);
    this.#db.prepare("DELETE FROM sticks WHERE id = ?").run(id);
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
      .prepare("SELECT id, name FROM sticks WHERE pair_code_hash = ? AND pair_expires_at > ?")
      .get(sha256(cleanCode(code)), Date.now());
    if (!row) return null;
    const token = newToken();
    this.#db
      .prepare(
        `UPDATE sticks SET token_hash = ?, pair_code_hash = NULL, pair_expires_at = NULL, board = ?, firmware = ?,
         last_seen_at = ?, synced_revision = NULL, synced_at = NULL, total_bytes = NULL, free_bytes = NULL, error = NULL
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
      .prepare("UPDATE sticks SET last_seen_at = ? WHERE token_hash = ? RETURNING id")
      .get(Date.now(), sha256(token));
    return row ? Number(row.id) : null;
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

/** Create the list of files that belong on a stick, with their paths. */
export function buildManifest(
  basePath: string,
  assigned: Assigned,
  library: { folders: Folder[]; files: LibraryFile[] },
): Manifest {
  const folders = new Map(library.folders.map((folder) => [folder.id, folder]));
  const childFolders = Map.groupBy(library.folders, (folder) => folder.parentId);
  const childFiles = Map.groupBy(library.files, (file) => file.folderId);
  const chosen = new Set(assigned.folderIds);

  /** Check if this folder or one of its parents is assigned. */
  const covered = (folderId: number | null): boolean => {
    for (let id = folderId; id !== null; id = folders.get(id)?.parentId ?? null) if (chosen.has(id)) return true;
    return false;
  };

  // Folders from different places can have the same name, so number the duplicates.
  const used = new Set<string>();
  const freeName = (name: string, isFile: boolean): string => {
    let free = name;
    for (let n = 2; used.has(nameKey(free)); n++) free = numberedName(name, n, isFile);
    used.add(nameKey(free));
    return free;
  };

  const files: ManifestFile[] = [];
  const skipped: Manifest["skipped"] = [];
  const add = (path: string, file: LibraryFile): void => {
    const reason = pathProblem(path);
    if (reason) skipped.push({ path, reason });
    else files.push({ path, size: file.size, sha256: file.sha256 });
  };
  const addTree = (folderId: number, path: string): void => {
    for (const file of childFiles.get(folderId) ?? []) add(`${path}/${file.name}`, file);
    for (const folder of childFolders.get(folderId) ?? []) addTree(folder.id, `${path}/${folder.name}`);
  };

  const prefix = basePath ? `${basePath}/` : "";
  for (const id of assigned.folderIds) {
    const folder = folders.get(id);
    if (folder && !covered(folder.parentId)) addTree(id, prefix + freeName(folder.name, false));
  }
  for (const file of library.files) {
    const chosenHere = assigned.fileIds.includes(file.id) || (assigned.root && file.folderId === null);
    if (chosenHere && !covered(file.folderId)) add(prefix + freeName(file.name, true), file);
  }

  files.sort((a, b) => (a.path < b.path ? -1 : a.path > b.path ? 1 : 0));
  const revision = createHash("sha256").update(JSON.stringify(files)).digest("hex").slice(0, 32);
  return { revision, files, skipped };
}
