import { randomUUID } from "node:crypto";
import { copyFileSync, rmSync } from "node:fs";
import { HttpError } from "./errors.ts";
import type { Upload } from "./library.ts";
import type { StickCopy } from "./types.ts";

const KEEP_MS = 60 * 60 * 1000;
const MAX_COPIES = 100;

interface Copy extends StickCopy {
  stickId: number;
  path: string;
  upload: Upload | null;
  usedAt: number;
}

/** Temporary copies of files that are only on a stick, to show them in the dashboard. */
export class StickCopies {
  #copies = new Map<string, Copy>();

  /** Start a copy. `get` waits for the stick to send the file. */
  start(stickId: number, file: { path: string; size: number }, get: (copy: StickCopy) => Promise<Upload>): StickCopy {
    if (this.#copies.size >= MAX_COPIES) throw new HttpError(429, "Too many files are open. Try again later.");
    const copy: Copy = {
      id: randomUUID(), stickId, path: file.path, size: file.size, bytesDone: 0, ready: false, error: null, upload: null, usedAt: Date.now(),
    };
    this.#copies.set(copy.id, copy);
    get(copy).then(
      (upload) => {
        // The copy could be closed in the meantime.
        if (!this.#copies.has(copy.id)) return rmSync(upload.temp, { force: true });
        Object.assign(copy, { upload, size: upload.size, bytesDone: upload.size, ready: true });
      },
      (error: Error) => (copy.error = error instanceof HttpError ? error.message : "Something went wrong."),
    );
    return this.describe(copy.id);
  }

  #find(id: string): Copy {
    const copy = this.#copies.get(id);
    if (!copy) throw new HttpError(404, "This copy is gone. Open the file again.");
    copy.usedAt = Date.now();
    return copy;
  }

  describe(id: string): StickCopy {
    const { size, bytesDone, ready, error } = this.#find(id);
    return { id, size, bytesDone, ready, error };
  }

  /** Get a copy that is ready, with the stick and path it came from. */
  open(id: string): { stickId: number; path: string; upload: Upload } {
    const { stickId, path, upload } = this.#find(id);
    if (!upload) throw new HttpError(409, "The stick is still sending this file.");
    return { stickId, path, upload };
  }

  /** Run something with a second copy of the file, because the library moves the file that it gets. */
  use<T>(upload: Upload, work: (upload: Upload) => T): T {
    const temp = `${upload.temp}-${randomUUID()}`;
    try {
      copyFileSync(upload.temp, temp);
      return work({ ...upload, temp });
    } catch (error) {
      throw (error as NodeJS.ErrnoException).code === "ENOSPC" ? new HttpError(507, "The server is full.") : error;
    } finally {
      rmSync(temp, { force: true });
    }
  }

  close(id: string): void {
    const copy = this.#copies.get(id);
    this.#copies.delete(id);
    if (copy?.upload) rmSync(copy.upload.temp, { force: true });
  }

  /** Delete the copies that nobody used for a while. */
  clean(): void {
    for (const [id, copy] of this.#copies) if (Date.now() - copy.usedAt > KEEP_MS) this.close(id);
  }
}
