import { createHash, randomUUID } from "node:crypto";
import { createWriteStream, mkdirSync, readdirSync, renameSync, rmSync, statfsSync } from "node:fs";
import { open, rm } from "node:fs/promises";
import { join } from "node:path";
import type { DatabaseSync } from "node:sqlite";
import { Readable, Transform } from "node:stream";
import { pipeline } from "node:stream/promises";
import { transaction } from "./db.ts";
import { HttpError } from "./errors.ts";
import { formatBytes } from "./format.ts";
import type { Log } from "./log.ts";
import { cleanName, nameKey, numberedName } from "./names.ts";
import type { Folder, LibraryFile, ServerStorage, TrashItem } from "./types.ts";

/** A file that was received, but is not in the library yet. */
export interface Upload {
  temp: string;
  size: number;
  sha256: string;
}

export interface UploadLimits {
  maxBytes: number;
  expectedBytes?: number;
}

const FILE_COLUMNS = 'id, folder_id AS "folderId", name, size, sha256, updated_at AS "updatedAt"';
const FOLDER_COLUMNS = 'id, parent_id AS "parentId", name';

/**
 * The file library. Names and folders are in the database, contents are on disk.
 * Contents are stored by their SHA-256, so identical files are stored once.
 */
export class Library {
  #db: DatabaseSync;
  #blobDir: string;
  #tempDir: string;
  #log: Log;

  constructor(db: DatabaseSync, dataDir: string, log: Log) {
    this.#db = db;
    this.#log = log;
    this.#blobDir = join(dataDir, "files");
    this.#tempDir = join(dataDir, "incoming");
    mkdirSync(this.#blobDir, { recursive: true });
    mkdirSync(this.#tempDir, { recursive: true });
    // Remove unfinished uploads from before a restart.
    for (const name of readdirSync(this.#tempDir)) rmSync(join(this.#tempDir, name), { force: true });
  }

  folders(): Folder[] {
    return this.#db.prepare(`SELECT ${FOLDER_COLUMNS} FROM folders WHERE trash_id IS NULL ORDER BY id`).all() as unknown as Folder[];
  }

  files(): LibraryFile[] {
    return this.#db.prepare(`SELECT ${FILE_COLUMNS} FROM files WHERE trash_id IS NULL ORDER BY id`).all() as unknown as LibraryFile[];
  }

  folder(id: number): Folder {
    const row = this.#db.prepare(`SELECT ${FOLDER_COLUMNS} FROM folders WHERE id = ? AND trash_id IS NULL`).get(id);
    if (!row) throw new HttpError(404, "This folder doesn't exist anymore.");
    return row as unknown as Folder;
  }

  file(id: number): LibraryFile {
    const row = this.#db.prepare(`SELECT ${FILE_COLUMNS} FROM files WHERE id = ? AND trash_id IS NULL`).get(id);
    if (!row) throw new HttpError(404, "This file doesn't exist anymore.");
    return row as unknown as LibraryFile;
  }

  /**
   * Get the path of a file or folder in the library.
   * @returns For example "Flowers/rose.pes"
   */
  #pathOf(parentId: number | null, name: string): string {
    const parent = parentId === null ? null : this.folder(parentId);
    return parent ? `${this.#pathOf(parent.parentId, parent.name)}/${name}` : name;
  }

  /** Log the new path of a file or folder, if it changed. */
  #logMove(oldPath: string, newPath: string): void {
    if (oldPath !== newPath) this.#log.info("Library", `${oldPath} is now ${newPath}`);
  }

  /** Get the storage space of the server. */
  storage(): ServerStorage {
    const disk = statfsSync(this.#blobDir);
    // Files with the same contents are stored once. Deleted files count until they are deleted for good.
    const row = this.#db.prepare("SELECT ifnull(sum(size), 0) AS bytes FROM (SELECT DISTINCT sha256, size FROM files)").get()!;
    return { totalBytes: disk.blocks * disk.bsize, freeBytes: disk.bavail * disk.bsize, fileBytes: Number(row.bytes) };
  }

  trashCount(): number {
    return Number(this.#db.prepare("SELECT count(*) AS count FROM trash").get()!.count);
  }

  blobPath(sha256: string): string {
    return join(this.#blobDir, sha256.slice(0, 2), sha256);
  }

  createFolder(parentId: number | null, rawName: unknown): Folder {
    const name = cleanName(rawName);
    if (parentId !== null) this.folder(parentId);
    this.#checkFree(parentId, name, {});
    const { lastInsertRowid } = this.#db
      .prepare("INSERT INTO folders (parent_id, name, name_key) VALUES (?, ?, ?)")
      .run(parentId, name, nameKey(name));
    this.#log.info("Library", `Folder ${this.#pathOf(parentId, name)} made`);
    return this.folder(Number(lastInsertRowid));
  }

  updateFolder(id: number, change: { name?: unknown; parentId?: number | null }): Folder {
    const folder = this.folder(id);
    const name = change.name === undefined ? folder.name : cleanName(change.name);
    const parentId = change.parentId === undefined ? folder.parentId : change.parentId;
    for (let up = parentId; up !== null; up = this.folder(up).parentId) {
      if (up === id) throw new HttpError(400, "A folder can't be moved into itself.");
    }
    this.#checkFree(parentId, name, { folderId: id });
    const oldPath = this.#pathOf(folder.parentId, folder.name);
    this.#db
      .prepare("UPDATE folders SET parent_id = ?, name = ?, name_key = ? WHERE id = ?")
      .run(parentId, name, nameKey(name), id);
    this.#logMove(oldPath, this.#pathOf(parentId, name));
    return this.folder(id);
  }

  /**
   * Move a folder and everything in it to the trash.
   * @returns The trash id, to restore it
   */
  deleteFolder(id: number): number {
    const { parentId, name } = this.folder(id);
    const path = this.#pathOf(parentId, name);
    const trashId = transaction(this.#db, () => {
      const trashId = this.#newTrash("folder", id);
      const tree = `WITH RECURSIVE tree(id) AS (
        SELECT ? UNION ALL
        SELECT folders.id FROM folders JOIN tree ON folders.parent_id = tree.id WHERE folders.trash_id IS NULL)`;
      this.#db.prepare(`${tree} UPDATE files SET trash_id = ? WHERE trash_id IS NULL AND folder_id IN tree`).run(id, trashId);
      this.#db.prepare(`${tree} UPDATE folders SET trash_id = ? WHERE id IN tree`).run(id, trashId);
      return trashId;
    });
    this.#log.info("Library", `Folder ${path} moved to the trash`);
    return trashId;
  }

  updateFile(id: number, change: { name?: unknown; folderId?: number | null }): LibraryFile {
    const file = this.file(id);
    const name = change.name === undefined ? file.name : cleanName(change.name);
    const folderId = change.folderId === undefined ? file.folderId : change.folderId;
    if (folderId !== null) this.folder(folderId);
    this.#checkFree(folderId, name, { fileId: id });
    this.#db
      .prepare("UPDATE files SET folder_id = ?, name = ?, name_key = ? WHERE id = ?")
      .run(folderId, name, nameKey(name), id);
    this.#logMove(this.#pathOf(file.folderId, file.name), this.#pathOf(folderId, name));
    return this.file(id);
  }

  /**
   * Move a file to the trash.
   * @returns The trash id, to restore it
   */
  deleteFile(id: number): number {
    const { folderId, name } = this.file(id);
    const trashId = transaction(this.#db, () => {
      const newId = this.#newTrash("file", id);
      this.#db.prepare("UPDATE files SET trash_id = ? WHERE id = ?").run(newId, id);
      return newId;
    });
    this.#log.info("Library", `${this.#pathOf(folderId, name)} moved to the trash`);
    return trashId;
  }

  #newTrash(kind: TrashItem["kind"], itemId: number): number {
    const { lastInsertRowid } = this.#db
      .prepare("INSERT INTO trash (kind, item_id, deleted_at) VALUES (?, ?, ?)")
      .run(kind, itemId, Date.now());
    return Number(lastInsertRowid);
  }

  /** List the deleted items, newest first. */
  trash(): TrashItem[] {
    return this.#db
      .prepare(
        `SELECT trash.id, kind, deleted_at AS "deletedAt",
           CASE kind WHEN 'folder' THEN (SELECT name FROM folders WHERE id = item_id)
                     ELSE (SELECT name FROM files WHERE id = item_id) END AS name,
           (SELECT count(*) FROM files WHERE trash_id = trash.id) AS "fileCount",
           (SELECT ifnull(sum(size), 0) FROM files WHERE trash_id = trash.id) AS bytes
         FROM trash ORDER BY trash.id DESC`,
      )
      .all() as unknown as TrashItem[];
  }

  /**
   * Put a deleted item back. It goes to the top of the library if its folder is gone,
   * and gets a number if its name is taken.
   */
  restore(trashId: number): { kind: TrashItem["kind"]; id: number; name: string } {
    const row = this.#db.prepare("SELECT kind, item_id FROM trash WHERE id = ?").get(trashId);
    if (!row) throw new HttpError(404, "This item was deleted for good.");
    const kind = row.kind as TrashItem["kind"];
    const id = Number(row.item_id);
    const [table, parentColumn] = kind === "folder" ? ["folders", "parent_id"] : ["files", "folder_id"];
    const restored = transaction(this.#db, () => {
      const item = this.#db.prepare(`SELECT name, ${parentColumn} AS parent FROM ${table} WHERE id = ?`).get(id)!;
      const parentExists = this.#db.prepare("SELECT 1 FROM folders WHERE id = ? AND trash_id IS NULL").get(item.parent ?? 0);
      const parentId = parentExists ? Number(item.parent) : null;
      let name = String(item.name);
      for (let n = 2; this.#nameTaken(parentId, name); n++) name = numberedName(String(item.name), n, kind === "file");
      this.#db
        .prepare(`UPDATE ${table} SET ${parentColumn} = ?, name = ?, name_key = ? WHERE id = ?`)
        .run(parentId, name, nameKey(name), id);
      this.#db.prepare("UPDATE folders SET trash_id = NULL WHERE trash_id = ?").run(trashId);
      this.#db.prepare("UPDATE files SET trash_id = NULL WHERE trash_id = ?").run(trashId);
      this.#db.prepare("DELETE FROM trash WHERE id = ?").run(trashId);
      return { kind, id, name, parentId };
    });
    this.#log.info("Library", `${this.#pathOf(restored.parentId, restored.name)} restored from the trash`);
    return { kind, id, name: restored.name };
  }

  /** Delete the items for good that were moved to the trash before this time. */
  emptyTrash(before: number): void {
    const contents = this.#db.prepare("SELECT DISTINCT sha256 FROM files WHERE trash_id IS NOT NULL").all();
    const { changes } = this.#db.prepare("DELETE FROM trash WHERE deleted_at < ?").run(before);
    if (!changes) return;
    for (const row of contents) this.#dropBlobIfUnused(String(row.sha256));
    this.#log.info("Library", `${changes} ${changes === 1 ? "item" : "items"} in the trash deleted for good`);
  }

  /** Add an uploaded file. The library only changes when the upload is complete. */
  async addFile(
    source: Readable,
    options: { folderId: number | null; name: unknown; replace: boolean } & UploadLimits,
  ): Promise<LibraryFile> {
    const name = cleanName(options.name);
    this.#checkUploadTarget(options.folderId, name, options.replace);
    const upload = await this.receive(source, options);
    try {
      return this.#store(upload, options.folderId, name, options.replace);
    } finally {
      await rm(upload.temp, { force: true });
    }
  }

  /**
   * Replace the contents of a file.
   * @param oldSha256 The contents that the user started with
   */
  async changeContents(id: number, source: Readable, oldSha256: unknown, limits: UploadLimits): Promise<LibraryFile> {
    this.#unchangedFile(id, oldSha256);
    const upload = await this.receive(source, limits);
    try {
      const { folderId, name } = this.#unchangedFile(id, oldSha256);
      return this.#store(upload, folderId, name, true);
    } finally {
      await rm(upload.temp, { force: true });
    }
  }

  /** Get a file, but only if it still has these contents. */
  #unchangedFile(id: number, sha256: unknown): LibraryFile {
    const file = this.file(id);
    if (file.sha256 !== sha256) throw new HttpError(409, "Somebody else changed this file. Open it again to see the changes.");
    return file;
  }

  /**
   * Save an upload in a temporary file. The caller has to delete it.
   * @param onPart Is called with the number of bytes of each part
   */
  async receive(source: Readable, limits: UploadLimits, onPart?: (bytes: number) => void): Promise<Upload> {
    const temp = join(this.#tempDir, randomUUID());
    const hash = createHash("sha256");
    let size = 0;
    const meter = new Transform({
      transform(chunk: Buffer, _encoding, done) {
        size += chunk.length;
        if (size > limits.maxBytes) {
          done(new HttpError(413, `The file is too large. The maximum is ${Math.floor(limits.maxBytes / 1048576)} MB.`));
          return;
        }
        hash.update(chunk);
        onPart?.(chunk.length);
        done(null, chunk);
      },
    });
    try {
      await pipeline(source, meter, createWriteStream(temp, { flags: "wx" }));
      if (limits.expectedBytes !== undefined && size !== limits.expectedBytes) {
        throw new HttpError(400, "The upload was interrupted. Try again.");
      }
      // Write to disk before updating the database, in case the power goes out.
      const handle = await open(temp, "r+");
      await handle.sync().finally(() => handle.close());
      return { temp, size, sha256: hash.digest("hex") };
    } catch (error) {
      await rm(temp, { force: true });
      throw (error as NodeJS.ErrnoException).code === "ENOSPC" ? new HttpError(507, "The server is full.") : error;
    }
  }

  /** Move an upload into the library. This doesn't wait for anything, so another request can't change the library in between. */
  #store({ temp, size, sha256 }: Upload, folderId: number | null, name: string, replace: boolean): LibraryFile {
    const old = this.#checkUploadTarget(folderId, name, replace);
    mkdirSync(join(this.#blobDir, sha256.slice(0, 2)), { recursive: true });
    renameSync(temp, this.blobPath(sha256));
    const id = transaction(this.#db, () => {
      if (old) {
        this.#db
          .prepare("UPDATE files SET name = ?, size = ?, sha256 = ?, updated_at = ? WHERE id = ?")
          .run(name, size, sha256, Date.now(), old.id);
        return old.id;
      }
      const { lastInsertRowid } = this.#db
        .prepare("INSERT INTO files (folder_id, name, name_key, size, sha256, updated_at) VALUES (?, ?, ?, ?, ?, ?)")
        .run(folderId, name, nameKey(name), size, sha256, Date.now());
      return Number(lastInsertRowid);
    });
    if (old) this.#dropBlobIfUnused(old.sha256);
    this.#log.info("Library", `${this.#pathOf(folderId, name)} ${old ? "changed" : "added"}, ${formatBytes(size)}`);
    return this.file(id);
  }

  /**
   * Move an upload to a path in the library, for example "Flowers/rose.pes". Makes the folders that don't exist yet.
   * If the same file is already there, nothing changes.
   */
  storeAt(upload: Upload, path: string, replace: boolean): LibraryFile {
    const folders = path.split("/").map(cleanName);
    const name = folders.pop()!;
    let folderId: number | null = null;
    const missing: string[] = [];
    for (const folder of folders) {
      const found: Folder | undefined = missing.length
        ? undefined
        : this.folders().find((other) => other.parentId === folderId && nameKey(other.name) === nameKey(folder));
      if (found) folderId = found.id;
      else missing.push(folder);
    }
    if (!missing.length) {
      const old = this.files().find((file) => file.folderId === folderId && nameKey(file.name) === nameKey(name));
      if (old?.sha256 === upload.sha256) return old;
      if (old && !replace) throw new HttpError(409, `The library already has a different file called "${old.name}" here.`, { canReplace: true });
    }
    for (const folder of missing) folderId = this.createFolder(folderId, folder).id;
    return this.#store(upload, folderId, name, replace);
  }

  /**
   * Check if a file can be uploaded to this folder.
   * @returns The file it replaces, or null if there is none
   */
  #checkUploadTarget(folderId: number | null, name: string, replace: boolean): LibraryFile | null {
    if (folderId !== null) this.folder(folderId);
    const row = this.#db
      .prepare(`SELECT ${FILE_COLUMNS} FROM files WHERE ifnull(folder_id, 0) = ? AND name_key = ? AND trash_id IS NULL`)
      .get(folderId ?? 0, nameKey(name)) as unknown as LibraryFile | undefined;
    this.#checkFree(folderId, name, replace && row ? { fileId: row.id } : {});
    return row ?? null;
  }

  #checkFree(parentId: number | null, name: string, except: { fileId?: number; folderId?: number }): void {
    if (this.#nameTaken(parentId, name, except)) throw new HttpError(409, `"${name}" already exists in this folder.`);
  }

  #nameTaken(parentId: number | null, name: string, except: { fileId?: number; folderId?: number } = {}): boolean {
    const row = this.#db
      .prepare(
        `SELECT 1 FROM folders WHERE trash_id IS NULL AND ifnull(parent_id, 0) = :parent AND name_key = :key AND id <> :folder
         UNION ALL
         SELECT 1 FROM files WHERE trash_id IS NULL AND ifnull(folder_id, 0) = :parent AND name_key = :key AND id <> :file`,
      )
      .get({ parent: parentId ?? 0, key: nameKey(name), folder: except.folderId ?? 0, file: except.fileId ?? 0 });
    return row !== undefined;
  }

  #dropBlobIfUnused(sha256: string): void {
    if (!this.#db.prepare("SELECT 1 FROM files WHERE sha256 = ?").get(sha256)) {
      rmSync(this.blobPath(sha256), { force: true });
    }
  }
}
