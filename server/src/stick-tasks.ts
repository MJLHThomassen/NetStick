import { randomBytes } from "node:crypto";
import { EventEmitter, once } from "node:events";
import { HttpError } from "./errors.ts";
import type { Upload } from "./library.ts";
import type { StickSettings } from "./types.ts";

/** Something that a stick has to do. */
export type TaskWork =
  | { type: "send-file"; path: string }
  | ({ type: "settings" } & StickSettings)
  | { type: "open-page"; code: string }
  | { type: "install-firmware"; version: string; size: number; sha256: string; signature: string };
export type Task = { id: string } & TaskWork;

interface Job {
  task: Task;
  /** Is called with the number of bytes that the stick has sent. */
  onProgress: (bytesDone: number) => void;
  resolve: (upload: Upload | null) => void;
  reject: (error: Error) => void;
}

const MAX_JOBS = 100;
/** The maximum number of tasks in one answer. */
const MAX_SENT = 8;
/** Give up if a stick does nothing for this long. */
const SILENT_MS = 45 * 1000;
/** Wait until nothing changed for this long before a stick syncs, because each sync disconnects the USB drive. */
const QUIET_MS = 3000;

/** The tasks for the sticks. They are only in memory, because somebody is waiting for the result. */
export class StickTasks {
  #jobs = new Map<number, Job[]>();
  /** When a stick last did something, by stick id. */
  #activeAt = new Map<number, number>();
  #events = new EventEmitter().setMaxListeners(0);
  #changedAt = 0;
  #uploads = 0;
  #stopped = false;
  #timer = setInterval(() => this.#dropSilent(), 5000).unref();

  /**
   * Give a task to a stick, and wait until it is done. Throws an error if it fails.
   * @returns The file that the stick sent, or null for other tasks
   */
  async run(stickId: number, work: TaskWork, onProgress: Job["onProgress"] = () => {}): Promise<Upload | null> {
    const jobs = this.#jobs.get(stickId) ?? [];
    if (jobs.length >= MAX_JOBS) throw new HttpError(429, "The stick is busy. Try again later.");
    if (!jobs.length) this.active(stickId);
    const done = new Promise<Upload | null>((resolve, reject) => {
      jobs.push({ task: { id: randomBytes(8).toString("hex"), ...work }, onProgress, resolve, reject });
    });
    this.#jobs.set(stickId, jobs);
    this.#events.emit("wake");
    return done;
  }

  /** Find a task that isn't done yet. */
  find(stickId: number, taskId: string): Pick<Job, "task" | "onProgress"> {
    const job = this.#jobs.get(stickId)?.find(({ task }) => task.id === taskId);
    if (!job) throw new HttpError(404, "This isn't needed anymore.");
    return job;
  }

  /** End a task. The result is the file that the stick sent, null, or an error. */
  finish(stickId: number, taskId: string, result: Upload | null | Error): void {
    this.find(stickId, taskId);
    this.active(stickId);
    this.#remove(stickId, ({ task }) => task.id === taskId, result);
  }

  /** Stop the tasks of a stick, for example because it was removed. */
  cancel(stickId: number, reason: string): void {
    this.#remove(stickId, () => true, new HttpError(409, reason));
  }

  #remove(stickId: number, matches: (job: Job) => boolean, result: Upload | null | Error): void {
    const jobs = this.#jobs.get(stickId) ?? [];
    this.#jobs.set(stickId, jobs.filter((job) => !matches(job)));
    for (const job of jobs.filter(matches)) {
      if (result instanceof Error) job.reject(result);
      else job.resolve(result);
    }
  }

  /** Remember that a stick is doing something. */
  active(stickId: number): void {
    this.#activeAt.set(stickId, Date.now());
  }

  #dropSilent(): void {
    for (const [stickId, jobs] of this.#jobs) {
      if (jobs.length && Date.now() - this.#activeAt.get(stickId)! > SILENT_MS) {
        this.cancel(stickId, "The stick doesn't answer. Check if it is turned on.");
      }
    }
  }

  /** Tell the waiting sticks that files or settings changed. */
  changed(): void {
    this.#changedAt = Date.now();
    this.#events.emit("wake");
  }

  /**
   * Let the sticks wait with syncing until an upload is done.
   * @returns A function to call when the upload is done
   */
  startUpload(): () => void {
    this.#uploads++;
    return () => {
      this.#uploads--;
      this.changed();
    };
  }

  /**
   * Give a task to a stick, but don't wait longer than this for the answer.
   * @returns True if the stick did it in time
   */
  async runWithin(limitMs: number, stickId: number, work: TaskWork): Promise<boolean> {
    let timer: NodeJS.Timeout | undefined;
    const done = this.run(stickId, work);
    const { task } = this.#jobs.get(stickId)!.at(-1)!;
    timer = setTimeout(() => this.#remove(stickId, (job) => job.task === task, new HttpError(504, "Too late.")), limitMs);
    return done.then(() => true, () => false).finally(() => clearTimeout(timer));
  }

  /**
   * Wait until there is something to do for a stick.
   * @param needsSync Checks if the stick has an old file list
   * @param savedTasks Gets the tasks that are not in memory
   * @returns The tasks. The list is empty if the time is over, or if the stick has to sync.
   */
  async next(stickId: number, waitMs: number, needsSync: () => boolean, savedTasks: () => Task[], signal: AbortSignal): Promise<Task[]> {
    const end = Date.now() + waitMs;
    for (;;) {
      const waiting = (this.#jobs.get(stickId) ?? []).map(({ task }) => task);
      const tasks = [...waiting, ...savedTasks()].slice(0, MAX_SENT);
      const now = Date.now();
      if (tasks.length || now >= end || this.#stopped || signal.aborted) return tasks;
      let until = end;
      if (needsSync() && this.#uploads === 0) {
        if (now >= this.#changedAt + QUIET_MS) return [];
        until = Math.min(end, this.#changedAt + QUIET_MS);
      }
      const stop = AbortSignal.any([signal, AbortSignal.timeout(until - now)]);
      await once(this.#events, "wake", { signal: stop }).catch(() => {});
    }
  }

  /** Stop everything, because the server stops. */
  stop(): void {
    this.#stopped = true;
    clearInterval(this.#timer);
    for (const stickId of this.#jobs.keys()) this.cancel(stickId, "The server stopped.");
    this.#events.emit("wake");
  }
}
