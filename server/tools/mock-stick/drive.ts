// The files on the mock stick, with the same rules as on a real one.
import { existsSync, mkdirSync, readdirSync, renameSync, rmSync, statSync, writeFileSync } from "node:fs";
import { dirname, join, relative } from "node:path";
import type { SimStick } from "../sim-stick.ts";

/** A line of GET /api/files. */
export type Entry = { path: string; folder: true } | { path: string; size: number; version: number; own: boolean; changed: number };

/** An answer that is not OK. */
export class PageError extends Error {
  readonly status: number;

  constructor(status: number, message: string) {
    super(message);
    this.status = status;
  }
}

const EXTRA_ROOM = 64 * 1024;
const LIST_MS = 500;
const HIDDEN = /(^|\/)\.|^netstick\.|^System Volume Information(\/|$)/i;

/** Check a path, so that nobody can use files outside the drive. */
function checkPath(path: unknown): string {
  const isSafe =
    typeof path === "string" &&
    !/^netstick\./i.test(path) &&
    path.split("/").every((name) => name !== "" && !name.endsWith(".") && !/[\x00-\x1f\\:*?"<>|]/.test(name));
  if (!isSafe) throw new PageError(400, "The drive can't use this name.");
  return path;
}

export class Drive {
  #stick: SimStick;
  #entries: Entry[] = [];
  #listedAt = 0;

  constructor(stick: SimStick) {
    this.#stick = stick;
  }

  #full(path: string): string {
    return join(this.#stick.drive, path);
  }

  /**
   * List the files and folders.
   * @returns The list. It can be half a second old
   */
  list(): Entry[] {
    if (Date.now() - this.#listedAt > LIST_MS) {
      this.#entries = this.#read();
      this.#listedAt = Date.now();
    }
    return this.#entries;
  }

  #read(): Entry[] {
    const entries: Entry[] = [];
    for (const found of readdirSync(this.#stick.drive, { recursive: true, withFileTypes: true })) {
      const full = join(found.parentPath, found.name);
      const path = relative(this.#stick.drive, full).replaceAll("\\", "/");
      if (HIDDEN.test(path)) continue;
      if (found.isDirectory()) {
        entries.push({ path, folder: true });
        continue;
      }
      const info = found.isFile() && statSync(full, { throwIfNoEntry: false });
      if (info) entries.push({ path, size: info.size, version: Math.floor(info.mtimeMs) % 2 ** 32, own: !this.#stick.isFromServer(path), changed: Math.floor(info.mtimeMs / 1000) });
    }
    return entries.sort((a, b) => (a.path < b.path ? -1 : 1));
  }

  /**
   * Get a file for the browser.
   * @returns The full path
   */
  find(path: unknown): string {
    const full = this.#full(checkPath(path));
    if (!statSync(full, { throwIfNoEntry: false })?.isFile()) throw new PageError(404, "This is not on the stick anymore.");
    return full;
  }

  /** Check that the user may change this file or folder. */
  #checkOwn(path: string): void {
    if (!existsSync(this.#full(path))) throw new PageError(404, "This is not on the stick anymore.");
    const isFromServer = this.#read().some((entry) => "own" in entry && !entry.own && (entry.path === path || entry.path.startsWith(`${path}/`)));
    if (isFromServer) throw new PageError(409, "This comes from the server. Change it there.");
  }

  #checkFree(path: string): void {
    if (existsSync(this.#full(path))) throw new PageError(409, "This name is already used on the stick.");
  }

  save(name: unknown, data: Buffer): void {
    const path = checkPath(name);
    this.#checkFree(path);
    if (this.#stick.freeBytes < data.length + EXTRA_ROOM) throw new PageError(507, "There is not enough room on the stick.");
    this.#change(() => {
      mkdirSync(dirname(this.#full(path)), { recursive: true });
      writeFileSync(this.#full(path), data);
    });
  }

  makeFolder(name: unknown): void {
    const path = checkPath(name);
    this.#checkFree(path);
    this.#change(() => mkdirSync(this.#full(path), { recursive: true }));
  }

  move(from: unknown, to: unknown): void {
    const [source, target] = [checkPath(from), checkPath(to)];
    this.#checkOwn(source);
    // On most computers, "Rose.pes" and "rose.pes" are the same file.
    if (source.toLowerCase() !== target.toLowerCase()) this.#checkFree(target);
    if (target.startsWith(`${source}/`)) throw new PageError(400, "The drive can't use this name.");
    this.#change(() => {
      mkdirSync(dirname(this.#full(target)), { recursive: true });
      renameSync(this.#full(source), this.#full(target));
    });
  }

  remove(name: unknown): void {
    const path = checkPath(name);
    this.#checkOwn(path);
    this.#change(() => rmSync(this.#full(path), { recursive: true }));
  }

  #change(change: () => void): void {
    try {
      change();
    } catch {
      throw new PageError(500, "The stick can't change its drive.");
    } finally {
      this.#listedAt = 0;
    }
  }
}
