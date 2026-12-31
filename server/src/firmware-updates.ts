import { randomBytes } from "node:crypto";
import type { DatabaseSync } from "node:sqlite";
import { HttpError } from "./errors.ts";
import { type Build, isNewer } from "./firmware.ts";
import type { Task } from "./stick-tasks.ts";
import type { FirmwareUpdate } from "./types.ts";

/** A stick should be back within this time after it restarts with new firmware. */
const RESTART_MS = 5 * 60 * 1000;

/** An update as it is saved in the database, so it survives a restart of the server. */
interface SavedUpdate extends Build {
  /** The id of the task for the stick. */
  id: string;
  state: FirmwareUpdate["state"];
  error: string | null;
  /** When the state changed. */
  at: number;
}

/** The firmware updates that people started. */
export class FirmwareUpdates {
  #db: DatabaseSync;
  /** How much of the firmware each stick has, by stick id. */
  #bytesDone = new Map<number, number>();

  constructor(db: DatabaseSync) {
    this.#db = db;
  }

  #get(stickId: number): SavedUpdate | null {
    const row = this.#db.prepare("SELECT firmware_update FROM sticks WHERE id = ?").get(stickId);
    return row?.firmware_update ? JSON.parse(String(row.firmware_update)) : null;
  }

  #save(stickId: number, update: SavedUpdate | null): void {
    this.#db.prepare("UPDATE sticks SET firmware_update = ? WHERE id = ?").run(update && JSON.stringify(update), stickId);
  }

  #setState(stickId: number, update: SavedUpdate, state: SavedUpdate["state"], error: string | null = null): void {
    this.#save(stickId, { ...update, state, error, at: Date.now() });
  }

  /** Get the update of a stick with this task id. */
  #withTask(stickId: number, taskId: string): SavedUpdate {
    const update = this.#get(stickId);
    if (update?.id !== taskId) throw new HttpError(404, "This isn't needed anymore.");
    return update;
  }

  /** Describe the update of a stick for the dashboard. */
  describe(stickId: number): FirmwareUpdate | null {
    const update = this.#get(stickId);
    if (!update) return null;
    const { version, size, state, error, at } = update;
    return {
      version, size, state, error,
      bytesDone: Math.min(size, this.#bytesDone.get(stickId) ?? 0),
      isLate: state === "restarting" && Date.now() - at > RESTART_MS,
    };
  }

  /** Check if an update is going on. */
  isBusy(stickId: number): boolean {
    const update = this.#get(stickId);
    return update !== null && update.state !== "failed";
  }

  start(stickId: number, build: Build): void {
    if (this.isBusy(stickId)) throw new HttpError(409, "The stick is already updating.");
    this.#bytesDone.delete(stickId);
    this.#save(stickId, { ...build, id: randomBytes(8).toString("hex"), state: "copying", error: null, at: Date.now() });
  }

  /** Stop an update. This is not possible anymore when the stick restarts, unless it doesn't come back. */
  cancel(stickId: number): void {
    if (this.#get(stickId)?.state === "restarting" && !this.describe(stickId)!.isLate) {
      throw new HttpError(409, "The stick is already restarting with the new firmware.");
    }
    this.#save(stickId, null);
  }

  /** Get the task for a stick that has to copy new firmware. */
  tasks(stickId: number): Task[] {
    const update = this.#get(stickId);
    if (update?.state !== "copying") return [];
    const { id, version, size, sha256, signature } = update;
    return [{ id, type: "install-firmware", version, size, sha256, signature }];
  }

  /** Find the firmware that a stick may download. */
  build(stickId: number, sha256: string): Build {
    const update = this.#get(stickId);
    if (!update || update.sha256 !== sha256) throw new HttpError(404, "This firmware isn't for this stick.");
    return update;
  }

  setBytesDone(stickId: number, bytes: number): void {
    this.#bytesDone.set(stickId, bytes);
  }

  /** Save how much of the firmware a stick downloaded. */
  setProgress(stickId: number, taskId: string, bytes: number | null): void {
    const { state, size } = this.#withTask(stickId, taskId);
    if (state !== "copying") throw new HttpError(404, "This isn't needed anymore.");
    if (bytes === null || bytes > size) throw new HttpError(400, "The progress is not valid.");
    this.setBytesDone(stickId, bytes);
  }

  /** Check if a task is a firmware update. */
  hasTask(stickId: number, taskId: string): boolean {
    return this.#get(stickId)?.id === taskId;
  }

  /** Handle the answer of a stick. Without an error the firmware is ready to install. */
  answer(stickId: number, taskId: string, error: string | null): void {
    const update = this.#withTask(stickId, taskId);
    if (error) this.#setState(stickId, update, "failed", error);
    else if (update.state === "copying") this.#setState(stickId, update, "waiting");
  }

  /** Let a stick restart with the new firmware. Throws an error if the update was cancelled. */
  restart(stickId: number, taskId: string): void {
    const update = this.#withTask(stickId, taskId);
    if (update.state === "failed") throw new HttpError(404, "This isn't needed anymore.");
    if (update.state !== "restarting") this.#setState(stickId, update, "restarting");
  }

  /** Check if an update is done, now that we know which version a stick has. */
  setVersion(stickId: number, version: string): void {
    const update = this.#get(stickId);
    if (!update) return;
    if (update.version === version || isNewer(version, update.version)) this.#save(stickId, null);
    else if (update.state === "restarting") {
      this.#setState(stickId, update, "failed", "The update was interrupted. The stick uses the old firmware again.");
    }
  }

  /** Get the SHA-256 of all firmware that sticks still need. */
  inUse(): string[] {
    return this.#db
      .prepare("SELECT firmware_update FROM sticks WHERE firmware_update IS NOT NULL")
      .all()
      .map((row) => (JSON.parse(String(row.firmware_update)) as SavedUpdate).sha256);
  }
}
