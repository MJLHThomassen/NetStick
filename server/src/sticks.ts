import { createHash } from "node:crypto";
import type { DatabaseSync } from "node:sqlite";
import { newCode, newToken, sha256, showCode } from "./auth.ts";
import { transaction } from "./db.ts";
import { HttpError } from "./errors.ts";
import type { FirmwareUpdates } from "./firmware-updates.ts";
import type { Firmware } from "./firmware.ts";
import type { Library } from "./library.ts";
import type { Upload } from "./library.ts";
import type { Log } from "./log.ts";
import { checkStickPath, cleanBasePath, cleanName, nameKey, pathProblem } from "./names.ts";
import { toggle } from "./selection.ts";
import { Tree } from "./tree.ts";
import type { Folder, LibraryFile, OwnFile, Progress, Selection, Stick, StickDevice } from "./types.ts";

const PAIR_MS = 15 * 60 * 1000;
/** Long enough that nobody can guess the code from a proof in that time. */
const PAIR_CODE_LENGTH = 12;
/** The code that is put on a stick together with the firmware. Nobody has to type it, and it stays valid until it is used. */
const FLASH_CODE_LENGTH = 24;

interface StickRow {
  id: number;
  name: string;
  base_path: string;
  root: number;
  root_left_out: number;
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
  /** The settings on the stick, as JSON. */
  device: string | null;
}

export interface ManifestFile {
  path: string;
  size: number;
  sha256: string;
  /** When the contents last changed, in seconds since 1970. */
  changed: number;
}

export interface Manifest {
  /** Hash of the file list. */
  revision: string;
  files: ManifestFile[];
  /** Assigned files that don't fit on a stick. */
  skipped: { path: string; reason: string }[];
}

/** What is on a stick. With `mirror` that is everything except `leftOut`. */
interface Assigned extends Selection {
  mirror: boolean;
  leftOut: Selection;
}

/** The choice of a stick, or what it leaves out of the mirror. */
type List = "chosen" | "leftOut";
const TABLE_END = { chosen: "", leftOut: "_left_out" };
const ROOT_COLUMN = { chosen: "root", leftOut: "root_left_out" };

/** What a stick is downloading. */
interface Downloads {
  files: number | null;
  bytes: number | null;
  path: string | null;
  at: number;
  /** The files that were sent, by path. */
  downloads: Map<string, { bytes: number; complete: boolean }>;
}

// Hide the progress if we hear nothing from the stick for this long.
const PROGRESS_MS = 60 * 1000;

export class Sticks {
  #db: DatabaseSync;
  #library: Library;
  #firmware: Firmware;
  #updates: FirmwareUpdates;
  #pollSeconds: number;
  #log: Log;
  /** The sticks that were online the last time we looked. */
  #online = new Set<number>();
  /** Downloads that are going on, by stick id. */
  #progress = new Map<number, Downloads>();
  /** The revision of the last file list that each stick got. */
  #given = new Map<number, string>();
  /** The last name that was sent to each stick, and the name that the stick reported after that. */
  #sentNames = new Map<number, { name: string; reported: string | null }>();

  constructor(db: DatabaseSync, library: Library, firmware: Firmware, updates: FirmwareUpdates, pollSeconds: number, log: Log) {
    this.#db = db;
    this.#log = log;
    this.#library = library;
    this.#firmware = firmware;
    this.#updates = updates;
    this.#pollSeconds = pollSeconds;
  }

  #row(id: number): StickRow {
    const row = this.#db.prepare("SELECT * FROM sticks WHERE id = ? AND deleted_at IS NULL").get(id);
    if (!row) throw new HttpError(404, "This stick doesn't exist anymore.");
    return row as unknown as StickRow;
  }

  /** Check if a stick wasn't removed. */
  exists(id: number): boolean {
    return this.#db.prepare("SELECT 1 FROM sticks WHERE id = ? AND deleted_at IS NULL").get(id) !== undefined;
  }

  #selection(row: StickRow, list: List): Selection {
    const ids = (kind: "folder" | "file") =>
      this.#db
        .prepare(
          `SELECT id FROM stick_${kind}s${TABLE_END[list]} JOIN ${kind}s ON id = ${kind}_id
           WHERE stick_id = ? AND trash_id IS NULL ORDER BY id`,
        )
        .all(row.id)
        .map((item) => Number(item.id));
    return { root: (list === "chosen" ? row.root : row.root_left_out) === 1, folderIds: ids("folder"), fileIds: ids("file") };
  }

  #assigned(row: StickRow): Assigned {
    return { ...this.#selection(row, "chosen"), mirror: row.mirror === 1, leftOut: this.#selection(row, "leftOut") };
  }

  /** Check if a stick is online. It can miss two syncs, because Wi-Fi can drop out. */
  #isOnline(row: Pick<StickRow, "id" | "last_seen_at">): boolean {
    return this.#progressOf(row.id) !== null || (row.last_seen_at !== null && Date.now() - row.last_seen_at < this.#pollSeconds * 3000);
  }

  /** Log which sticks went online or offline since the last time. */
  logOnline(): void {
    const rows = this.#db.prepare("SELECT id, last_seen_at FROM sticks WHERE token_hash IS NOT NULL AND deleted_at IS NULL").all() as unknown as StickRow[];
    const online = new Set(rows.filter((row) => this.#isOnline(row)).map(({ id }) => id));
    for (const { id } of rows) {
      if (online.has(id) && !this.#online.has(id)) this.#log.stick(id, "Online");
      if (!online.has(id) && this.#online.has(id)) this.#log.stick(id, "Offline");
    }
    this.#online = online;
  }

  list(): Stick[] {
    const library = { folders: this.#library.folders(), files: this.#library.files() };
    const rows = this.#db.prepare("SELECT * FROM sticks WHERE deleted_at IS NULL ORDER BY id").all() as unknown as StickRow[];
    return rows.map((row) => this.#describe(row, library));
  }

  get(id: number): Stick {
    return this.#describe(this.#row(id), { folders: this.#library.folders(), files: this.#library.files() });
  }

  #describe(row: StickRow, library: { folders: Folder[]; files: LibraryFile[] }): Stick {
    const assigned = this.#assigned(row);
    const progress = this.#progressOf(row.id);
    const manifest = buildManifest(row.base_path, assigned, library);
    const device: StickDevice | null = row.device === null ? null : JSON.parse(row.device);
    return {
      id: row.id,
      name: row.name,
      basePath: row.base_path,
      paired: row.token_hash !== null,
      pairing: row.pair_expires_at !== null && row.pair_expires_at > Date.now(),
      online: this.#isOnline(row),
      board: row.board,
      firmware: row.firmware,
      lastSeenAt: row.last_seen_at,
      upToDate: row.synced_revision === manifest.revision,
      syncedAt: row.synced_at,
      totalBytes: row.total_bytes,
      freeBytes: row.free_bytes,
      error: row.error,
      progress,
      ...assigned,
      fileCount: manifest.files.length,
      fileBytes: manifest.files.reduce((sum, file) => sum + file.size, 0),
      skipped: manifest.skipped,
      ownFiles: row.own_at === null ? null : { count: row.own_count ?? 0, at: row.own_at },
      device,
      newFirmware: device && this.#firmware.newerFor(device.updateBoard, row.firmware),
      firmwareUpdate: this.#updates.describe(row.id),
    };
  }

  create(name: unknown) {
    const { lastInsertRowid } = this.#db.prepare("INSERT INTO sticks (name) VALUES (?)").run(cleanName(name));
    this.#log.stick(Number(lastInsertRowid), "Added to the dashboard");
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
    const stick = this.get(id);
    if (stick.name !== row.name) this.#log.stick(id, `Was called ${row.name} before`);
    if (stick.basePath !== row.base_path) this.#log.stick(id, stick.basePath ? `Files go in the folder ${stick.basePath}` : "Files don't go in a folder anymore");
    if (stick.mirror !== (row.mirror === 1)) this.#log.stick(id, stick.mirror ? "Gets the whole library" : "Gets only the chosen files");
    return stick;
  }

  /** Remove a stick. It can be restored until it is deleted for good. */
  remove(id: number): void {
    this.#row(id);
    this.#db.prepare("UPDATE sticks SET deleted_at = ? WHERE id = ?").run(Date.now(), id);
    this.#log.stick(id, "Removed from the dashboard");
  }

  restore(id: number) {
    this.#db.prepare("UPDATE sticks SET deleted_at = NULL WHERE id = ?").run(id);
    this.#log.stick(id, "Restored");
    return this.get(id);
  }

  /** Delete the sticks for good that were removed before this time. */
  emptyTrash(before: number): void {
    this.#db.prepare("DELETE FROM sticks WHERE deleted_at < ?").run(before);
  }

  /** Put a file or folder on a stick, or take it off. On a mirroring stick this changes what is left out. */
  assign(id: number, kind: "folder" | "file", itemId: number, on: boolean): Stick {
    const mirror = this.#row(id).mirror === 1;
    const { name } = kind === "folder" ? this.#library.folder(itemId) : this.#library.file(itemId);
    const table = `stick_${kind}s${TABLE_END[mirror ? "leftOut" : "chosen"]}`;
    this.#db
      .prepare(
        on !== mirror
          ? `INSERT OR IGNORE INTO ${table} (stick_id, ${kind}_id) VALUES (?, ?)`
          : `DELETE FROM ${table} WHERE stick_id = ? AND ${kind}_id = ?`,
      )
      .run(id, itemId);
    this.#logChoice(id, name, on);
    return this.get(id);
  }

  #logChoice(id: number, name: string, on: boolean): void {
    this.#log.stick(id, on ? `${name} chosen for this stick` : `${name} taken off this stick`);
  }

  /** Replace the choice of a stick, or what it leaves out. Items that are in the trash stay in the list. */
  choose(id: number, list: List, contents: Selection): Stick {
    this.#row(id);
    transaction(this.#db, () => {
      this.#db.prepare(`UPDATE sticks SET ${ROOT_COLUMN[list]} = ? WHERE id = ?`).run(contents.root ? 1 : 0, id);
      for (const [kind, ids] of [["folder", contents.folderIds], ["file", contents.fileIds]] as const) {
        const table = `stick_${kind}s${TABLE_END[list]}`;
        this.#db
          .prepare(`DELETE FROM ${table} WHERE stick_id = ? AND ${kind}_id IN (SELECT id FROM ${kind}s WHERE trash_id IS NULL)`)
          .run(id);
        const add = this.#db.prepare(
          `INSERT OR IGNORE INTO ${table} (stick_id, ${kind}_id) SELECT ?, id FROM ${kind}s WHERE id = ? AND trash_id IS NULL`,
        );
        for (const itemId of ids) add.run(id, itemId);
      }
    });
    this.#log.stick(id, "The choice of files changed");
    return this.get(id);
  }

  /** Put the files that are not in a folder on this stick, or take them off. */
  assignRoot(id: number, on: boolean): Stick {
    const mirror = this.#row(id).mirror === 1;
    this.#db.prepare(`UPDATE sticks SET ${ROOT_COLUMN[mirror ? "leftOut" : "chosen"]} = ? WHERE id = ?`).run(on !== mirror ? 1 : 0, id);
    this.#logChoice(id, "Root", on);
    return this.get(id);
  }

  /** Create a new pairing code. The old pairing works until the new code is used. */
  newPairCode(id: number): { pairCode: string; pairExpiresAt: number } {
    const code = newCode(PAIR_CODE_LENGTH);
    const expires = Date.now() + PAIR_MS;
    this.#savePairCode(id, code, expires);
    return { pairCode: showCode(code), pairExpiresAt: expires };
  }

  /** Create the pairing code to put on a stick together with the firmware. It replaces an older code. */
  newFlashCode(id: number): string {
    const code = newCode(FLASH_CODE_LENGTH);
    this.#savePairCode(id, code, Number.MAX_SAFE_INTEGER);
    return code;
  }

  #savePairCode(id: number, code: string, expires: number): void {
    this.#row(id);
    this.#db.prepare("UPDATE sticks SET pair_code_hash = ?, pair_expires_at = ? WHERE id = ?").run(sha256(code), expires, id);
  }

  /** @returns The sticks that can be paired now, with the SHA-256 of their code */
  waitingForPairing(): { id: number; codeHash: string }[] {
    return this.#db
      .prepare("SELECT id, pair_code_hash FROM sticks WHERE pair_code_hash IS NOT NULL AND pair_expires_at > ? AND deleted_at IS NULL")
      .all(Date.now())
      .map((row) => ({ id: Number(row.id), codeHash: String(row.pair_code_hash) }));
  }

  /**
   * Pair a stick that knows its pairing code.
   * @returns The token and name of the stick, or null if the code was used or replaced in the meantime
   */
  pair({ id, codeHash }: { id: number; codeHash: string }, about: { board?: string; firmware?: string }): { token: string; name: string } | null {
    const row = this.#db.prepare("SELECT id, name FROM sticks WHERE id = ? AND pair_code_hash = ? AND deleted_at IS NULL").get(id, codeHash);
    if (!row) return null;
    const token = newToken();
    this.#progress.delete(Number(row.id));
    this.#given.delete(Number(row.id));
    this.#sentNames.delete(Number(row.id));
    this.#db
      .prepare(
        `UPDATE sticks SET token_hash = ?, pair_code_hash = NULL, pair_expires_at = NULL, board = ?, firmware = ?,
         last_seen_at = ?, synced_revision = NULL, synced_at = NULL, total_bytes = NULL, free_bytes = NULL, error = NULL,
         own_files = NULL, own_count = NULL, own_at = NULL, device = NULL, firmware_update = NULL
         WHERE id = ?`,
      )
      .run(sha256(token), about.board ?? null, about.firmware ?? null, Date.now(), Number(row.id));
    this.#log.stick(id, `Paired${about.firmware ? `, with firmware ${about.firmware}` : ""}`);
    return { token, name: String(row.name) };
  }

  /** Disconnect a stick. It keeps its choice of files, and can be paired again. */
  disconnect(id: number): void {
    this.#progress.delete(id);
    this.#given.delete(id);
    this.#sentNames.delete(id);
    this.#db
      .prepare(
        `UPDATE sticks SET token_hash = NULL, error = NULL, own_files = NULL, own_count = NULL, own_at = NULL,
         device = NULL, firmware_update = NULL WHERE id = ?`,
      )
      .run(id);
    this.#log.stick(id, "Disconnected from this server");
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

  /** Get the file list for a stick, and remember that the stick has it. */
  giveManifest(id: number): Manifest {
    const manifest = this.manifest(id);
    this.#given.set(id, manifest.revision);
    return manifest;
  }

  /** Check if the file list of a stick changed since it asked for it. */
  hasOldManifest(id: number): boolean {
    const given = this.#given.get(id);
    return given !== undefined && given !== this.manifest(id).revision;
  }

  /** Save the firmware version of a stick. */
  setFirmware(id: number, version: string): void {
    this.#db.prepare("UPDATE sticks SET firmware = ? WHERE id = ?").run(version, id);
    this.#updates.setVersion(id, version);
  }

  /** Save the settings that a stick has. */
  setDevice(id: number, device: StickDevice): void {
    this.#row(id);
    this.#db.prepare("UPDATE sticks SET device = ? WHERE id = ?").run(JSON.stringify(device), id);
    const sent = this.#sentNames.get(id);
    if (sent) sent.reported ??= device.name;
  }

  /**
   * Get the name to send to a stick.
   * @returns The name, or null if the stick already has it
   */
  nameToSend(id: number): string | null {
    const { name, device } = this.get(id);
    if (!device || device.name === name) return null;
    // A stick can shorten a long name, so don't send the same name again and again.
    const sent = this.#sentNames.get(id);
    if (sent?.name === name && (sent.reported === null || sent.reported === device.name)) return null;
    this.#sentNames.set(id, { name, reported: null });
    return name;
  }

  /** Send the name again the next time. */
  forgetSentName(id: number): void {
    this.#sentNames.delete(id);
  }

  /** Find a file on a stick that NetStick didn't put there. */
  ownFile(id: number, path: unknown): OwnFile {
    const file = this.ownFiles(id).files.find((own) => own.path === path);
    if (!file) throw new HttpError(404, "This file isn't on the stick anymore.");
    return file;
  }

  /** Put a file from a stick in the library at the same path, and choose it for that stick. */
  addFromStick(id: number, upload: Upload, stickPath: unknown, replace: boolean): LibraryFile {
    const path = checkStickPath(stickPath);
    const base = this.#row(id).base_path;
    const isInBase = !base || nameKey(path).startsWith(`${nameKey(base)}/`);
    const file = this.#library.storeAt(upload, base && isInBase ? path.slice(base.length + 1) : path, replace);
    // A file outside the folder of the stick would go to another place on the stick, so don't choose it.
    if (!isInBase) return file;
    const tree = new Tree(this.#library.folders(), this.#library.files());
    const stick = this.#assigned(this.#row(id));
    const { files } = buildManifest(base, stick, tree);
    if (!files.some((other) => nameKey(other.path) === nameKey(path))) {
      this.choose(id, stick.mirror ? "leftOut" : "chosen", toggle(tree, stick, { kind: "file", id: file.id }).list);
    }
    return file;
  }

  /** Get the progress of a stick, or null if it isn't downloading. */
  #progressOf(id: number): Progress | null {
    const found = this.#progress.get(id);
    if (!found || Date.now() - found.at > PROGRESS_MS) return null;
    const downloads = [...found.downloads.values()];
    const bytesDone = downloads.reduce((sum, download) => sum + download.bytes, 0);
    const filesDone = downloads.filter((download) => download.complete).length;
    return {
      files: found.files,
      bytes: found.bytes,
      filesDone: Math.min(filesDone, found.files ?? Infinity),
      bytesDone: Math.min(bytesDone, found.bytes ?? Infinity),
      path: found.path,
    };
  }

  /** Save the storage space of a stick. */
  setStorage(id: number, totalBytes: number, freeBytes: number): void {
    this.#db.prepare("UPDATE sticks SET total_bytes = ?, free_bytes = ? WHERE id = ?").run(totalBytes, freeBytes, id);
  }

  /** Remember how much a stick is going to download. */
  startProgress(id: number, files: number | null, bytes: number | null): void {
    this.#progress.set(id, { files, bytes, path: null, at: Date.now(), downloads: new Map() });
  }

  /**
   * Follow the download of one file, from the byte where it starts. A new download of the same file replaces the old one.
   * @returns Functions to call for each part that is sent, and when the file is complete
   */
  followDownload(id: number, path: string, start: number): { sent: (bytes: number) => void; complete: () => void } {
    if (!this.#progressOf(id)) this.startProgress(id, null, null);
    const progress = this.#progress.get(id)!;
    const download = { bytes: start, complete: false };
    progress.downloads.set(path, download);
    progress.path = path;
    progress.at = Date.now();
    return {
      sent(bytes) {
        download.bytes += bytes;
        progress.at = Date.now();
      },
      complete() {
        download.complete = true;
      },
    };
  }

  report(
    id: number,
    status: { revision: string | null; totalBytes: number | null; freeBytes: number | null; error: string | null; firmware: string | null },
  ): void {
    const old = this.#row(id);
    this.#progress.delete(id);
    this.#db
      .prepare("UPDATE sticks SET total_bytes = ?, free_bytes = ?, error = ?, firmware = ifnull(?, firmware) WHERE id = ?")
      .run(status.totalBytes, status.freeBytes, status.error, status.firmware, id);
    if (status.revision) {
      this.#db
        .prepare("UPDATE sticks SET synced_revision = ?, synced_at = ? WHERE id = ?")
        .run(status.revision, Date.now(), id);
    }
    if (status.error && status.error !== old.error) this.#log.stick(id, status.error, "warning");
    if (status.revision && status.revision !== old.synced_revision) this.#log.stick(id, "Synced");
    else if (old.error && !status.error) this.#log.stick(id, "The problem is solved");
  }
}

/** Create the list of files that belong on a stick. They have the same folders as in the library. */
export function buildManifest(
  basePath: string,
  assigned: Assigned,
  library: { folders: Folder[]; files: LibraryFile[] },
): Manifest {
  const folders = new Map(library.folders.map((folder) => [folder.id, folder]));
  const { mirror } = assigned;
  // The mirror starts with everything and takes these off. Otherwise we start with nothing and add these.
  const list = mirror ? assigned.leftOut : assigned;
  const listedFolders = new Set(list.folderIds);
  const listedFiles = new Set(list.fileIds);
  const start = { path: basePath ? `${basePath}/` : "", listed: false };

  const known = new Map<number, typeof start>();
  /** Get the path of a folder, and if the folder or a parent is in the list. */
  const place = (folderId: number | null): typeof start => {
    const folder = folderId === null ? undefined : folders.get(folderId);
    if (!folder) return start;
    let found = known.get(folder.id);
    if (!found) {
      const parent = place(folder.parentId);
      found = { path: `${parent.path}${folder.name}/`, listed: parent.listed || listedFolders.has(folder.id) };
      known.set(folder.id, found);
    }
    return found;
  };

  const files: ManifestFile[] = [];
  const skipped: Manifest["skipped"] = [];
  for (const file of library.files) {
    const folder = place(file.folderId);
    const listed = folder.listed || listedFiles.has(file.id) || (list.root && file.folderId === null);
    if (listed === mirror) continue;
    const path = folder.path + file.name;
    const reason = pathProblem(path);
    if (reason) skipped.push({ path, reason });
    else files.push({ path, size: file.size, sha256: file.sha256, changed: Math.floor(file.updatedAt / 1000) });
  }

  files.sort((a, b) => (a.path < b.path ? -1 : a.path > b.path ? 1 : 0));
  const revision = createHash("sha256").update(JSON.stringify(files)).digest("hex").slice(0, 32);
  return { revision, files, skipped };
}
