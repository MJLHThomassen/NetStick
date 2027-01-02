// Simulated stick that syncs a folder with the server, see docs/sync-protocol.md.
// mock-stick/main.ts adds the page and the screen.
import { createHash, randomBytes, timingSafeEqual } from "node:crypto";
import { existsSync, mkdirSync, readFileSync, readdirSync, renameSync, rmSync, rmdirSync, statSync, utimesSync, writeFileSync } from "node:fs";
import { dirname, join, relative } from "node:path";
import { startPairing } from "../src/pairing.ts";
import type { NewFirmware } from "../src/types.ts";
import { isNewer } from "../src/versions.ts";
import type { FirmwareState, SyncState } from "./mock-stick/screen.ts";

interface State {
  server: string;
  token: string;
  /** Browsers with this key can use the page of the stick. */
  accessKey: string;
  /** The user disconnected the stick, and uses it without a server. */
  isAlone: boolean;
  etag: string | null;
  /** SHA-256 per path of the files from the server. Other files on the drive belong to the user. */
  files: Record<string, string>;
  settings: Settings;
  /** The version of the pretend firmware. */
  firmware: string;
  /** The task and version of an update that is ready to install. The id is "" if the user started it on the stick. */
  update: { id: string; version: string } | null;
}

/** What the user can change on the stick. */
interface Settings {
  name: string;
  hostname: string;
  screen: { turn: number; seconds: number; hidden: string[] };
}

type Task = { id: string } & ({ type: "send-file"; path: string } | ({ type: "settings" } & Partial<Settings>) | { type: "open-page"; code: string } | InstallTask);

interface Build {
  version: string;
  size: number;
  sha256: string;
}
type InstallTask = { type: "install-firmware" } & Build;

const HOSTNAME = "netstick-sim";
const newState = (): State => ({
  server: "",
  token: "",
  accessKey: randomBytes(16).toString("hex"),
  isAlone: false,
  etag: null,
  files: {},
  settings: { name: "", hostname: HOSTNAME, screen: { turn: 0, seconds: 5, hidden: [] } },
  firmware: FIRMWARE,
  update: null,
});

const FIRMWARE = "0.1.0";
const RELEASES_URL = "https://github.com/MJLHThomassen/NetStick/releases/";
const PROGRESS_MS = 5000;
const CODE_MS = 60 * 1000;
const digest = (data: Buffer): string => createHash("sha256").update(data).digest("hex");

/** The server gave an answer that is not OK. */
class AnswerError extends Error {
  readonly status: number;

  constructor(status: number) {
    super(`The server answered ${status}`);
    this.status = status;
  }
}

/** Add "http://" if it is missing, and remove slashes from the end. */
function cleanAddress(address: string): string {
  return (address.includes("://") ? address : `http://${address}`).trim().replace(/\/+$/, "");
}

/** A line in the log of the stick, as its page gets it. */
interface StickLogLine {
  id: number;
  /** In seconds since 1970. */
  at: number;
  level: "info" | "warning" | "error";
  part: string;
  text: string;
}

const MAX_LOG_LINES = 20;

export class SimStick {
  readonly drive: string;
  readonly capacity: number;
  #statePath: string;
  #state: State;
  /** The last list of own files that was sent. */
  #sentOwnFiles = "";
  pollSeconds = 30;
  /** The code from the server to open the page of the stick once. */
  #openCode: { code: string; until: number } | null = null;
  readonly board: string;
  readonly #releasesUrl: string;
  /** Stops the wait for a task. */
  #waiting: AbortController | null = null;
  /** The port of the page of the stick, if it has one. */
  port: number | null = null;

  // What the stick is doing, for its page and its screen.
  syncState: SyncState = "connecting";
  message = "";
  /** When the last sync was done, or null. */
  syncedAt: number | null = null;
  progress = { done: 0, total: 0 };
  /** A file of the user that has the same name as a file from the server. */
  conflict: string | null = null;
  isFull = false;
  /** Firmware that the user can install, or null. */
  availableFirmware: Pick<NewFirmware, "version" | "notes"> | null = null;
  #build: Build | null = null;
  /** Why the last update didn't work. */
  firmwareError = "";
  isInstalling = false;
  /** The newest log lines, oldest first. */
  readonly logs: StickLogLine[] = [];
  /** Called for every new log line. */
  onLog: (line: StickLogLine) => void = () => {};
  #lastLogId = 0;
  #isCopying = false;

  constructor(server: string, dir: string, capacity = 64 * 1024 * 1024, board = "simulator", releasesUrl = RELEASES_URL) {
    this.#releasesUrl = releasesUrl;
    this.drive = join(dir, "drive");
    this.capacity = capacity;
    this.board = board;
    this.#statePath = join(dir, "state.json");
    mkdirSync(this.drive, { recursive: true });
    const saved = existsSync(this.#statePath) ? (JSON.parse(readFileSync(this.#statePath, "utf8")) as Partial<State>) : {};
    this.#state = { ...newState(), ...saved };
    if (server && !this.isAlone) this.#state.server = cleanAddress(server);
    this.#save();
    if (this.isAlone) this.#setAlone();
    else if (!this.paired) this.#setNotPaired();
    this.#log("info", "main", `Mock stick started, firmware ${this.firmware}`);
  }

  #log(level: StickLogLine["level"], part: string, text: string): void {
    const line = { id: ++this.#lastLogId, at: Math.floor(Date.now() / 1000), level, part, text };
    this.logs.push(line);
    if (this.logs.length > MAX_LOG_LINES) this.logs.shift();
    this.onLog(line);
  }

  get server(): string {
    return this.#state.server;
  }

  get accessKey(): string {
    return this.#state.accessKey;
  }

  /** The space of the drive that is not used. */
  get freeBytes(): number {
    return this.#storage().freeBytes;
  }

  /** Check if a file on the drive comes from the server. */
  isFromServer(path: string): boolean {
    return path in this.#state.files;
  }

  /** Stop waiting for tasks, and sync now. */
  wake(): void {
    this.#waiting?.abort();
  }

  /** Remove all settings. The files on the drive are kept. */
  reset(): void {
    this.#state = { ...newState(), files: this.#state.files };
    this.#save();
    this.syncedAt = null;
    this.#setNotPaired();
    this.wake();
  }

  #setNotPaired(): void {
    this.syncState = "not_paired";
    this.message = "The stick is not paired with a server.";
  }

  #setAlone(): void {
    this.syncState = "alone";
    this.message = "No server connected";
  }

  /** Disconnect from the server. All files stay on the drive and belong to the user. */
  async disconnect(): Promise<void> {
    const request = this.#fetch("/api/device/disconnect", {
      method: "POST",
      headers: { "content-type": "application/json" },
      body: "{}",
    });
    this.#state = { ...this.#state, server: "", token: "", isAlone: true, etag: null, files: {}, update: null };
    this.#save();
    this.syncedAt = null;
    this.progress = { done: 0, total: 0 };
    this.conflict = null;
    this.isFull = false;
    this.#setAlone();
    this.wake();
    await request.catch(() => {}); // then the server only sees that the stick is offline
  }

  get settings(): Settings {
    return this.#state.settings;
  }

  /** What the stick is doing with new firmware. */
  get firmwareState(): FirmwareState {
    if (this.isInstalling) return "installing";
    if (this.isReadyToUpdate) return "waiting";
    if (this.#isCopying) return "copying";
    return this.availableFirmware ? "available" : "none";
  }

  /** The version of the new firmware, or "". */
  get newVersion(): string {
    return this.#state.update?.version ?? this.availableFirmware?.version ?? "";
  }

  get firmware(): string {
    return this.#state.firmware;
  }

  /** True if new firmware waits until the machine doesn't use the drive. */
  get isReadyToUpdate(): boolean {
    return this.#state.update !== null;
  }

  get isAlone(): boolean {
    return this.#state.isAlone;
  }

  get paired(): boolean {
    return this.#state.token !== "";
  }

  #save(): void {
    writeFileSync(`${this.#statePath}.tmp`, JSON.stringify(this.#state, null, 2));
    renameSync(`${this.#statePath}.tmp`, this.#statePath);
  }

  #fetch(path: string, options: RequestInit = {}): Promise<Response> {
    return fetch(this.server + path, {
      ...options,
      headers: { authorization: `Bearer ${this.#state.token}`, ...options.headers },
      signal: options.signal ? AbortSignal.any([options.signal, AbortSignal.timeout(60_000)]) : AbortSignal.timeout(60_000),
    });
  }

  /**
   * Pair with a server.
   * @returns The name of the stick
   */
  async pair(code: string, server = this.server): Promise<string> {
    const address = cleanAddress(server);
    const pairing = await startPairing(code);
    const response = await fetch(`${address}/api/device/pair`, {
      method: "POST",
      headers: { "content-type": "application/json" },
      body: JSON.stringify({ ...pairing.request, board: "Simulated stick", firmware: this.firmware }),
    });
    const answer = (await response.json()) as { token: string; name: string; proof: string; error?: string };
    if (!response.ok) throw new Error(answer.error);
    if (!pairing.isServer(answer)) throw new Error("This is not the server that made the pairing code.");
    this.#state = { ...this.#state, server: address, token: answer.token, isAlone: false, etag: null, settings: { ...this.#state.settings, name: answer.name } };
    this.#save();
    this.#sentOwnFiles = "";
    this.syncState = "connecting";
    this.message = "The stick connects to the server.";
    this.#log("info", "sync", `Paired with ${address}`);
    this.wake();
    return answer.name;
  }

  /**
   * Sync the stick with the server.
   * @returns Changes, or null if there are none
   */
  async sync(): Promise<{ added: string[]; removed: string[] } | null> {
    const { token } = this.#state;
    try {
      const changes = await this.#update();
      if (token !== this.#state.token) return null; // the user disconnected the stick
      if (changes || this.syncState !== "ok") this.#log("info", "sync", "The files are up to date");
      this.syncState = "ok";
      this.message = "The files are up to date.";
      this.syncedAt = Date.now();
      return changes;
    } catch (error) {
      if (token === this.#state.token) this.#setFailed(error);
      throw error;
    } finally {
      await this.reportOwnFiles().catch(() => {});
    }
  }

  #setFailed(error: unknown): void {
    const old = this.message;
    this.message = error instanceof Error ? error.message : String(error);
    if (error instanceof AnswerError && error.status === 401) {
      this.syncState = "removed";
      this.message = "The server did not recognize this stick.";
    } else if (error instanceof TypeError) {
      this.syncState = "offline";
      this.message = "The stick can't reach the server.";
    } else {
      this.syncState = "failed";
    }
    if (this.message !== old) this.#log("error", "sync", this.message);
  }

  async #update(): Promise<{ added: string[]; removed: string[] } | null> {
    const response = await this.#fetch("/api/device/manifest", {
      headers: this.#state.etag ? { "if-none-match": this.#state.etag } : {},
    });
    if (response.status === 304 || !this.paired) return null;
    if (!response.ok) throw new AnswerError(response.status);
    const [header, ...entries] = (await response.text()).trimEnd().split("\n").map((line) => JSON.parse(line));
    // With an incomplete list we would delete files that are still assigned.
    if (header.netstick !== 1 || header.files !== entries.length) throw new Error("The file list arrived incomplete");
    this.pollSeconds = header.pollSeconds;

    const wanted = new Map<string, { path: string; size: number; sha256: string; changed: number }>(entries.map((e) => [e.path, e]));
    this.conflict = null;
    this.isFull = false;
    const added: string[] = [];
    const removed: string[] = [];
    try {
      // Remove files first to make room for new ones.
      for (const path of Object.keys(this.#state.files)) {
        if (wanted.has(path)) continue;
        this.#remove(path);
        this.#log("info", "drive", `${path} deleted`);
        removed.push(path);
      }
      const missing = [...wanted.values()].filter((file) => this.#state.files[file.path] !== file.sha256 || !existsSync(join(this.drive, file.path)));
      if (missing.length > 0 || removed.length > 0) this.syncState = "updating";
      this.message = "The stick updates its files.";
      this.progress = { done: 0, total: missing.length };
      if (missing.length > 0) await this.#sendProgress(missing).catch(() => {});
      for (const file of wanted.values()) {
        const target = join(this.drive, file.path);
        if (this.#state.files[file.path] === file.sha256 && existsSync(target)) continue;
        if (existsSync(target) && !(file.path in this.#state.files)) {
          // The user put this file here. Don't overwrite it, unless it is the same file.
          if (statSync(target).isDirectory() || digest(readFileSync(target)) !== file.sha256) {
            this.conflict = file.path;
            throw new Error(`${file.path} is already on the stick and was not put there by NetStick`);
          }
        } else {
          if (this.#used() + file.size > this.capacity) {
            this.isFull = true;
            throw new Error(`Not enough room for ${file.path}`);
          }
          await this.#download(file, target);
          this.#log("info", "drive", `${file.path} saved`);
          added.push(file.path);
          this.progress.done++;
        }
        this.#state.files[file.path] = file.sha256;
        this.#save();
      }
    } catch (error) {
      await this.#report(null, error instanceof Error ? error.message : String(error)).catch(() => {});
      throw error;
    }
    await this.#report(header.revision, null);
    this.#state.etag = response.headers.get("etag");
    this.#save();
    return { added, removed };
  }

  #storage(): { totalBytes: number; freeBytes: number } {
    return { totalBytes: this.capacity, freeBytes: Math.max(0, this.capacity - this.#used()) };
  }

  /** Tell the server how much there is to download. */
  async #sendProgress(files: { size: number }[]): Promise<void> {
    await this.#fetch("/api/device/progress", {
      method: "POST",
      headers: { "content-type": "application/json" },
      body: JSON.stringify({ files: files.length, bytes: files.reduce((sum, file) => sum + file.size, 0), ...this.#storage() }),
    });
  }

  async #download(file: { size: number; sha256: string; changed: number }, target: string): Promise<void> {
    const response = await this.#fetch(`/api/device/files/${file.sha256}`);
    if (!response.ok) throw new Error(`The server answered ${response.status} for a file`);
    const data = Buffer.from(await response.arrayBuffer());
    if (data.length !== file.size || digest(data) !== file.sha256) throw new Error("A file arrived damaged");
    mkdirSync(dirname(target), { recursive: true });
    writeFileSync(`${target}.part`, data);
    utimesSync(`${target}.part`, file.changed, file.changed);
    renameSync(`${target}.part`, target);
  }

  #remove(path: string): void {
    rmSync(join(this.drive, path), { force: true });
    delete this.#state.files[path];
    this.#save();
    // Remove empty folders.
    for (let dir = dirname(path); dir !== "."; dir = dirname(dir)) {
      const full = join(this.drive, dir);
      if (!existsSync(full)) continue;
      if (readdirSync(full).length > 0) break;
      rmdirSync(full);
    }
  }

  #used(): number {
    return readdirSync(this.drive, { recursive: true, withFileTypes: true })
      .filter((entry) => entry.isFile())
      .reduce((sum, entry) => sum + statSync(join(entry.parentPath, entry.name)).size, 0);
  }

  /** Send the files that NetStick didn't put on the drive, if the list changed. */
  async reportOwnFiles(): Promise<void> {
    const own = readdirSync(this.drive, { recursive: true, withFileTypes: true })
      .filter((entry) => entry.isFile())
      .map((entry) => join(entry.parentPath, entry.name))
      .map((full) => ({ path: relative(this.drive, full).replaceAll("\\", "/"), size: statSync(full).size }))
      .filter(({ path }) => !(path in this.#state.files) && !/(^|\/)\.|^netstick\.|^System Volume Information\//i.test(path))
      .sort((a, b) => (a.path < b.path ? -1 : 1));
    const files = own.slice(0, 2000);
    const lines = [...files, { files: files.length, more: own.length - files.length }];
    const text = lines.map((line) => JSON.stringify(line) + "\n").join("");
    if (text === this.#sentOwnFiles) return;
    const response = await this.#fetch("/api/device/own-files", {
      method: "POST",
      headers: { "content-type": "application/x-ndjson" },
      body: text,
    });
    if (response.ok) this.#sentOwnFiles = text;
  }

  /** Tell the server which settings the stick has. */
  async sendSettings(): Promise<void> {
    await this.#fetch("/api/device/settings", {
      method: "POST",
      headers: { "content-type": "application/json" },
      body: JSON.stringify({ ...this.#state.settings, ip: "127.0.0.1", ...(this.port && { port: this.port }), firmware: { board: this.board, version: this.firmware } }),
    });
  }

  /**
   * Ask the server what to do, and do it.
   * @returns The number of tasks. With 0, it is time to sync.
   */
  async doTasks(waitSeconds: number): Promise<number> {
    this.#waiting = new AbortController();
    const { signal } = this.#waiting;
    const response = await this.#fetch(`/api/device/tasks?wait=${waitSeconds}`, { signal }).catch((error: unknown) => {
      if (signal.aborted) return null;
      throw error;
    });
    if (!response) return 0;
    if (response.status === 204) return 0;
    if (!response.ok) throw new AnswerError(response.status);
    const { tasks } = (await response.json()) as { tasks: Task[] };
    for (const task of tasks) await this.#do(task);
    return tasks.length;
  }

  async #do(task: Task): Promise<void> {
    if (task.type === "send-file") {
      const full = join(this.drive, task.path);
      if (existsSync(full)) return this.#answer(task, "application/octet-stream", new Uint8Array(readFileSync(full)));
      return this.#answer(task, "application/json", JSON.stringify({ error: "This file isn't on the stick anymore." }));
    }
    if (task.type === "open-page") {
      this.#openCode = { code: task.code, until: Date.now() + CODE_MS };
      return this.#answer(task, "application/json", "{}");
    }
    if (task.type === "install-firmware") {
      const error = await this.#copyFirmware(task, task.id);
      return this.#answer(task, "application/json", JSON.stringify(error ? { error } : {}));
    }
    this.#change(task);
    await this.#answer(task, "application/json", "{}");
    await this.sendSettings();
  }

  #change({ name, hostname, screen }: Partial<Settings>): void {
    const { settings } = this.#state;
    if (name !== undefined) settings.name = name;
    if (hostname !== undefined) settings.hostname = hostname || HOSTNAME;
    if (screen !== undefined) settings.screen = screen;
    this.#save();
  }

  /** Change settings on the stick itself, and tell the server. */
  changeSettings(settings: Partial<Settings>): void {
    this.#change(settings);
    if (this.paired) this.sendSettings().catch(() => {});
  }

  /** Look for new firmware on GitHub. */
  async checkFirmware(): Promise<void> {
    const response = await fetch(`${this.#releasesUrl}latest/download/firmware.json`, { signal: AbortSignal.timeout(20_000) });
    if (!response.ok) throw new Error(`GitHub answered ${response.status}`);
    const { version, boards, notes } = (await response.json()) as { version: string; boards: Record<string, Omit<Build, "version">>; notes: NewFirmware["notes"] };
    const build = isNewer(version, this.firmware) ? boards[this.board] : undefined;
    this.#build = build ? { ...build, version } : null;
    this.availableFirmware = build ? { version, notes: notes.filter((note) => isNewer(note.version, this.firmware)) } : null;
  }

  /** Download the new firmware, because the user started the update on the stick. */
  async startUpdate(): Promise<void> {
    if (!this.#build || this.#isCopying) return;
    this.firmwareError = "";
    this.firmwareError = (await this.#copyFirmware(this.#build, "")) ?? "";
    this.wake();
  }

  /**
   * Download firmware from GitHub, and keep it until it can be installed.
   * @param taskId The task of the server, or "" if there is none
   * @returns What went wrong, or null
   */
  async #copyFirmware(build: Build, taskId: string): Promise<string | null> {
    this.#isCopying = true;
    try {
      const data = await this.#downloadFirmware(build, taskId);
      if (data.length !== build.size || digest(data) !== build.sha256) return "The new firmware arrived damaged.";
      // The server of this task can be gone after a disconnect.
      if (taskId && !this.paired) return "The stick was disconnected.";
      this.#state.update = { id: taskId, version: build.version };
      this.#save();
      return null;
    } catch {
      return "The stick can't reach GitHub.";
    } finally {
      this.#isCopying = false;
    }
  }

  async #downloadFirmware({ version }: Build, taskId: string): Promise<Buffer> {
    const url = `${this.#releasesUrl}download/firmware-v${version}/netstick-${this.board}-update.bin`;
    const response = await fetch(url, { signal: AbortSignal.timeout(60_000) });
    if (!response.ok || !response.body) throw new Error(`GitHub answered ${response.status}`);
    const parts: Uint8Array[] = [];
    let bytesDone = 0;
    let sentAt = 0;
    for await (const part of response.body) {
      parts.push(part);
      bytesDone += part.length;
      if (!taskId || Date.now() - sentAt < PROGRESS_MS) continue;
      sentAt = Date.now();
      await this.#fetch(`/api/device/tasks/${taskId}/progress`, {
        method: "POST",
        headers: { "content-type": "application/json" },
        body: JSON.stringify({ bytesDone }),
      }).catch(() => {}); // the download is more important
    }
    return Buffer.concat(parts);
  }

  /**
   * Install the firmware that is ready. A real stick does this when the machine doesn't use the drive.
   * @param problem Pretend that the new firmware doesn't work for this reason
   * @returns False if the update was cancelled
   */
  async installFirmware(problem?: string): Promise<boolean> {
    if (!this.#state.update) return false;
    const { id, version } = this.#state.update;
    this.#state.update = null;
    this.#save();
    if (id && !(await this.#fetch(`/api/device/tasks/${id}/start`, { method: "POST" })).ok) return false;
    if (problem) {
      this.firmwareError = problem;
      if (id) await this.#answer({ id }, "application/json", JSON.stringify({ error: problem }));
    } else {
      this.#state.firmware = version;
      this.availableFirmware = null;
      this.#save();
      if (this.paired) await this.sendSettings();
    }
    return true;
  }

  /**
   * Check a code to open the page of the stick, like POST /api/access on a real stick.
   * @returns The access key, or null if the code is wrong or too old
   */
  useOpenCode(code: string): string | null {
    const open = this.#openCode;
    if (!open || Date.now() > open.until || code.length !== open.code.length) return null;
    if (!timingSafeEqual(Buffer.from(code), Buffer.from(open.code))) return null;
    this.#openCode = null;
    return this.accessKey;
  }

  async #answer(task: { id: string }, type: string, body: string | Uint8Array<ArrayBuffer>): Promise<void> {
    await this.#fetch(`/api/device/tasks/${task.id}`, { method: "POST", headers: { "content-type": type }, body });
  }

  /** Put a file that is only on the stick on the server. */
  putOnServer(path: string, replace = false): Promise<Response> {
    return this.#fetch(`/api/device/files?path=${encodeURIComponent(path)}${replace ? "&replace=1" : ""}`, {
      method: "POST",
      headers: { "content-type": "application/octet-stream" },
      body: new Uint8Array(readFileSync(join(this.drive, path))),
    });
  }

  async #report(revision: string | null, error: string | null): Promise<void> {
    const response = await this.#fetch("/api/device/status", {
      method: "POST",
      headers: { "content-type": "application/json" },
      body: JSON.stringify({
        revision,
        error,
        firmware: this.firmware,
        ...this.#storage(),
      }),
    });
    if (!response.ok) throw new Error(`The server answered ${response.status} to the status report`);
  }
}
