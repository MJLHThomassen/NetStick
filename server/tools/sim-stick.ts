// Simulated stick that syncs a folder with the server, see docs/sync-protocol.md.
//
// First time, with a pairing code:
//   node sim-stick.ts http://localhost:8080 ./my-stick ABCD-EFGH
// After that:
//   node sim-stick.ts http://localhost:8080 ./my-stick
//
// The dashboard has this file as a download, with the name mock-stick.ts.
// Use --once to stop after one sync, and --board=t_dongle_s3 to try the firmware updates of that board.
import { createHash, randomBytes, timingSafeEqual } from "node:crypto";
import { existsSync, mkdirSync, readFileSync, readdirSync, renameSync, rmSync, rmdirSync, statSync, writeFileSync } from "node:fs";
import { basename, dirname, join, relative } from "node:path";
import { fileURLToPath } from "node:url";

interface State {
  token: string;
  etag: string | null;
  /** SHA-256 per path of the files from the server. Other files on the drive belong to the user. */
  files: Record<string, string>;
  settings: Settings;
  /** The version of the pretend firmware. */
  firmware: string;
  /** The task and version of an update that is ready to install. */
  update: { id: string; version: string } | null;
}

/** What the user can change on the stick. */
interface Settings {
  name: string;
  hostname: string;
  screen: { turn: number; seconds: number; hidden: string[] };
}

type Task = { id: string } & ({ type: "send-file"; path: string } | ({ type: "settings" } & Partial<Settings>) | { type: "open-page"; code: string } | InstallTask);

interface InstallTask {
  type: "install-firmware";
  version: string;
  size: number;
  sha256: string;
}

const HOSTNAME = "netstick-sim";
const newSettings = (): Settings => ({ name: "", hostname: HOSTNAME, screen: { turn: 0, seconds: 5, hidden: [] } });

const FIRMWARE = "0.1.0";
const CODE_MS = 60 * 1000;
const digest = (data: Buffer): string => createHash("sha256").update(data).digest("hex");

export class SimStick {
  readonly drive: string;
  readonly capacity: number;
  #server: string;
  #statePath: string;
  #state: State;
  /** The last list of own files that was sent. */
  #sentOwnFiles = "";
  pollSeconds = 30;
  /** The code from the server to open the page of the stick once. */
  #openCode: { code: string; until: number } | null = null;
  readonly board: string;

  constructor(server: string, dir: string, capacity = 64 * 1024 * 1024, board = "simulator") {
    this.#server = server.replace(/\/+$/, "");
    this.drive = join(dir, "drive");
    this.capacity = capacity;
    this.board = board;
    this.#statePath = join(dir, "state.json");
    mkdirSync(this.drive, { recursive: true });
    this.#state = existsSync(this.#statePath)
      ? (JSON.parse(readFileSync(this.#statePath, "utf8")) as State)
      : { token: "", etag: null, files: {}, settings: newSettings(), firmware: FIRMWARE, update: null };
    this.#state.settings ??= newSettings();
    this.#state.firmware ??= FIRMWARE;
    this.#state.update ??= null;
  }

  get settings(): Settings {
    return this.#state.settings;
  }

  get firmware(): string {
    return this.#state.firmware;
  }

  /** True if new firmware waits until the machine doesn't use the drive. */
  get isReadyToUpdate(): boolean {
    return this.#state.update !== null;
  }

  get paired(): boolean {
    return this.#state.token !== "";
  }

  #save(): void {
    writeFileSync(`${this.#statePath}.tmp`, JSON.stringify(this.#state, null, 2));
    renameSync(`${this.#statePath}.tmp`, this.#statePath);
  }

  #fetch(path: string, options: RequestInit = {}): Promise<Response> {
    return fetch(this.#server + path, {
      ...options,
      headers: { authorization: `Bearer ${this.#state.token}`, ...options.headers },
      signal: AbortSignal.timeout(60_000),
    });
  }

  async pair(code: string): Promise<string> {
    const response = await fetch(`${this.#server}/api/device/pair`, {
      method: "POST",
      headers: { "content-type": "application/json" },
      body: JSON.stringify({ code, board: "Simulated stick", firmware: this.firmware }),
    });
    const answer = (await response.json()) as { token: string; name: string; error?: string };
    if (!response.ok) throw new Error(answer.error);
    this.#state = { ...this.#state, token: answer.token, etag: null, settings: { ...this.#state.settings, name: answer.name } };
    this.#save();
    this.#sentOwnFiles = "";
    return answer.name;
  }

  /**
   * Sync the stick with the server.
   * @returns Changes, or null if there are none
   */
  async sync(): Promise<{ added: string[]; removed: string[] } | null> {
    try {
      return await this.#update();
    } finally {
      await this.#reportOwnFiles().catch(() => {});
    }
  }

  async #update(): Promise<{ added: string[]; removed: string[] } | null> {
    const response = await this.#fetch("/api/device/manifest", {
      headers: this.#state.etag ? { "if-none-match": this.#state.etag } : {},
    });
    if (response.status === 304) return null;
    if (!response.ok) throw new Error(`The server answered ${response.status}`);
    const [header, ...entries] = (await response.text()).trimEnd().split("\n").map((line) => JSON.parse(line));
    // With an incomplete list we would delete files that are still assigned.
    if (header.netstick !== 1 || header.files !== entries.length) throw new Error("The file list arrived incomplete");
    this.pollSeconds = header.pollSeconds;

    const wanted = new Map<string, { path: string; size: number; sha256: string }>(entries.map((e) => [e.path, e]));
    const added: string[] = [];
    const removed: string[] = [];
    try {
      // Remove files first to make room for new ones.
      for (const path of Object.keys(this.#state.files)) {
        if (wanted.has(path)) continue;
        this.#remove(path);
        removed.push(path);
      }
      const missing = [...wanted.values()].filter((file) => this.#state.files[file.path] !== file.sha256 || !existsSync(join(this.drive, file.path)));
      if (missing.length > 0) await this.#sendProgress(missing).catch(() => {});
      for (const file of wanted.values()) {
        const target = join(this.drive, file.path);
        if (this.#state.files[file.path] === file.sha256 && existsSync(target)) continue;
        if (existsSync(target) && !(file.path in this.#state.files)) {
          // The user put this file here. Don't overwrite it, unless it is the same file.
          if (statSync(target).isDirectory() || digest(readFileSync(target)) !== file.sha256) {
            throw new Error(`${file.path} is already on the stick and was not put there by NetStick`);
          }
        } else {
          if (this.#used() + file.size > this.capacity) throw new Error(`Not enough room for ${file.path}`);
          await this.#download(file, target);
          added.push(file.path);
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

  async #download(file: { size: number; sha256: string }, target: string): Promise<void> {
    const response = await this.#fetch(`/api/device/files/${file.sha256}`);
    if (!response.ok) throw new Error(`The server answered ${response.status} for a file`);
    const data = Buffer.from(await response.arrayBuffer());
    if (data.length !== file.size || digest(data) !== file.sha256) throw new Error("A file arrived damaged");
    mkdirSync(dirname(target), { recursive: true });
    writeFileSync(`${target}.part`, data);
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
  async #reportOwnFiles(): Promise<void> {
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
      body: JSON.stringify({ ...this.#state.settings, ip: "127.0.0.1", firmware: { board: this.board, version: this.firmware } }),
    });
  }

  /**
   * Ask the server what to do, and do it.
   * @returns The number of tasks. With 0, it is time to sync.
   */
  async doTasks(waitSeconds: number): Promise<number> {
    const response = await this.#fetch(`/api/device/tasks?wait=${waitSeconds}`);
    if (response.status === 204) return 0;
    if (!response.ok) throw new Error(`The server answered ${response.status}`);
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
    if (task.type === "install-firmware") return this.#copyFirmware(task);
    const { name, hostname, screen } = task;
    const { settings } = this.#state;
    if (name !== undefined) settings.name = name;
    if (hostname !== undefined) settings.hostname = hostname || HOSTNAME;
    if (screen !== undefined) settings.screen = screen;
    this.#save();
    await this.#answer(task, "application/json", "{}");
    await this.sendSettings();
  }

  async #copyFirmware(task: InstallTask & { id: string }): Promise<void> {
    const response = await this.#fetch(`/api/device/firmware/${task.sha256}`);
    const data = Buffer.from(await response.arrayBuffer());
    if (!response.ok || data.length !== task.size || digest(data) !== task.sha256) {
      return this.#answer(task, "application/json", JSON.stringify({ error: "The firmware is damaged." }));
    }
    this.#state.update = { id: task.id, version: task.version };
    this.#save();
    await this.#answer(task, "application/json", "{}");
  }

  /**
   * Install the firmware that is ready. A real stick does this when the machine doesn't use the drive.
   * @param problem Pretend that the new firmware doesn't work for this reason
   * @returns False if the update was cancelled
   */
  async installFirmware(problem?: string): Promise<boolean> {
    const { id, version } = this.#state.update!;
    this.#state.update = null;
    this.#save();
    const response = await this.#fetch(`/api/device/tasks/${id}/start`, { method: "POST" });
    if (!response.ok) return false;
    if (problem) {
      await this.#answer({ id }, "application/json", JSON.stringify({ error: problem }));
    } else {
      this.#state.firmware = version;
      this.#save();
      await this.sendSettings();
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
    return randomBytes(16).toString("hex");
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

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const once = process.argv.includes("--once");
  const board = process.argv.find((arg) => arg.startsWith("--board="))?.slice("--board=".length);
  const [server, dir, code] = process.argv.slice(2).filter((arg) => !arg.startsWith("--"));
  if (!server || !dir) {
    console.error(`Usage: node ${basename(process.argv[1])} <server address> <folder> [pairing code] [--once] [--board=<board>]`);
    process.exit(2);
  }
  const stick = new SimStick(server, dir, undefined, board);
  if (code) console.log(`Paired as "${await stick.pair(code)}"`);
  if (!stick.paired) {
    console.error("This stick isn't paired yet. Add the pairing code from the dashboard.");
    process.exit(2);
  }
  console.log(`Files go to ${stick.drive}`);
  await stick.sendSettings();
  for (;;) {
    let failed = false;
    try {
      const result = await stick.sync();
      if (result) console.log(`Synced: ${result.added.length} added, ${result.removed.length} removed`);
    } catch (error) {
      console.error(`Sync failed: ${error instanceof Error ? error.message : error}`);
      if (once) process.exit(1);
      failed = true;
    }
    if (once) break;
    try {
      while (await stick.doTasks(25)) {
        if (!stick.isReadyToUpdate) continue;
        console.log("New firmware is ready. It is installed in 5 seconds.");
        await new Promise((resolve) => setTimeout(resolve, 5000));
        console.log((await stick.installFirmware()) ? `The firmware is ${stick.firmware} now` : "The update was cancelled");
      }
    } catch {
      failed = true;
    }
    if (failed) await new Promise((resolve) => setTimeout(resolve, 5000));
  }
}
