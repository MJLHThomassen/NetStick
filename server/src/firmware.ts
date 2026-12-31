import { createHash } from "node:crypto";
import { existsSync, mkdirSync, readdirSync, renameSync, rmSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import type { DatabaseSync } from "node:sqlite";
import { BOARDS } from "./boards.ts";
import { HttpError } from "./errors.ts";
import type { CableFirmware, NewFirmware } from "./types.ts";

/** GitHub allows 60 requests per hour. */
const CHECK_MS = 2 * 60 * 1000;
const MAX_FIRMWARE_BYTES = 16 * 1024 * 1024;
const MAX_NOTES = 20;

/** The firmware for one type of board. */
export interface Build {
  version: string;
  size: number;
  sha256: string;
  /** Only sticks read this. It proves that the firmware comes from NetStick. */
  signature: string;
}

interface Release {
  version: string;
  page: string;
  builds: Record<string, Build & { url: string }>;
  /** The addresses of the files to install with the cable, by board. */
  cableFiles: Record<string, string>;
  /** The changes in this version and the ones before it, newest first. */
  notes: { version: string; text: string }[];
}

/** A release in the answer of GitHub. */
interface GitHubRelease {
  tag_name: string;
  draft: boolean;
  prerelease: boolean;
  body: string | null;
  html_url: string;
  assets: { name: string; browser_download_url: string }[];
}

/**
 * Compare two versions, for example "0.9.0" and "0.10.0".
 * @returns True if the first one is newer. False if one of them is not a version.
 */
export function isNewer(version: string, than: string): boolean {
  const [a, b] = [version, than].map((text) => /^(\d+)\.(\d+)\.(\d+)$/.exec(text)?.slice(1).map(Number));
  if (!a || !b) return false;
  const index = a.findIndex((part, i) => part !== b[i]);
  return index >= 0 && a[index]! > b[index]!;
}

async function download(url: string): Promise<Response> {
  const response = await fetch(url, { headers: { "User-Agent": "NetStick" }, signal: AbortSignal.timeout(60_000) });
  if (!response.ok) throw new Error(`${new URL(url).host} answered ${response.status}`);
  return response;
}

async function downloadFirmware(url: string): Promise<Buffer> {
  try {
    return Buffer.from(await (await download(url)).arrayBuffer());
  } catch {
    throw new HttpError(502, "The server can't download the firmware from GitHub. Check its internet connection and try again.");
  }
}

/** Read firmware.json of a release. */
function buildsFrom(json: unknown, version: string, assets: GitHubRelease["assets"]): Release["builds"] {
  const { version: fileVersion, boards } = Object(json);
  if (fileVersion !== version) throw new Error("firmware.json is for another version");
  const builds: Release["builds"] = {};
  for (const [board, value] of Object.entries(Object(boards))) {
    const { file, size, sha256, signature } = Object(value);
    const url = assets.find((asset) => asset.name === file)?.browser_download_url;
    const isValid =
      url && Number.isInteger(size) && size > 0 && size <= MAX_FIRMWARE_BYTES && /^[0-9a-f]{64}$/.test(sha256) &&
      typeof signature === "string" && signature.length <= 1000;
    if (!isValid) throw new Error(`firmware.json has a mistake for ${board}`);
    builds[board] = { version, size, sha256, signature, url };
  }
  return builds;
}

/** Find the files to install with the cable, for example netstick-t_dongle_s3.bin. */
function cableFilesFrom(assets: GitHubRelease["assets"]): Release["cableFiles"] {
  const urls = Object.keys(BOARDS).map((board) => {
    const asset = assets.find(({ name }) => name === `netstick-${board}.bin`);
    return [board, asset?.browser_download_url] as const;
  });
  return Object.fromEntries(urls.filter((entry): entry is [string, string] => entry[1] !== undefined));
}

/** Finds new firmware on GitHub, and keeps the files for the sticks. */
export class Firmware {
  #db: DatabaseSync;
  #dir: string;
  #url: string;
  #release: Release | null;
  #checkedAt = 0;
  #check: Promise<void> | null = null;
  /** Downloads that are going on, by SHA-256. */
  #downloads = new Map<string, Promise<void>>();

  /** @param url The list of releases on GitHub. With an empty text the server doesn't look for firmware. */
  constructor(db: DatabaseSync, dataDir: string, url: string) {
    this.#db = db;
    this.#dir = join(dataDir, "firmware");
    this.#url = url;
    const saved = db.prepare("SELECT value FROM settings WHERE key = 'firmware'").get();
    this.#release = url && saved ? JSON.parse(String(saved.value)) : null;
    mkdirSync(this.#dir, { recursive: true });
  }

  /** Look for a new release, at most once every 2 minutes. If the server is already looking, this waits for it. Throws an error if that fails. */
  async check(): Promise<void> {
    if (!this.#url) return;
    if (!this.#check && Date.now() - this.#checkedAt >= CHECK_MS) {
      this.#checkedAt = Date.now();
      this.#check = this.#findNewest().finally(() => (this.#check = null));
    }
    await this.#check;
  }

  async #findNewest(): Promise<void> {
    const releases = ((await (await download(this.#url)).json()) as GitHubRelease[])
      .filter(({ tag_name, draft, prerelease }) => /^firmware-v\d+\.\d+\.\d+$/.test(tag_name) && !draft && !prerelease)
      .map((release) => ({ ...release, version: release.tag_name.slice("firmware-v".length) }))
      .sort((a, b) => (isNewer(a.version, b.version) ? -1 : 1));
    const newest = releases[0];
    if (newest) {
      const list = newest.assets.find((asset) => asset.name === "firmware.json");
      if (!list) throw new Error(`Release ${newest.tag_name} has no firmware.json`);
      this.#release = {
        version: newest.version,
        page: newest.html_url,
        builds: buildsFrom(await (await download(list.browser_download_url)).json(), newest.version, newest.assets),
        cableFiles: cableFilesFrom(newest.assets),
        notes: releases.slice(0, MAX_NOTES).map(({ version, body }) => ({ version, text: (body ?? "").trim().slice(0, 5000) })),
      };
    } else {
      this.#release = null;
    }
    this.#db
      .prepare("INSERT INTO settings (key, value) VALUES ('firmware', ?) ON CONFLICT (key) DO UPDATE SET value = excluded.value")
      .run(JSON.stringify(this.#release));
  }

  /**
   * Find newer firmware for a stick.
   * @returns The new firmware, or null if there is none
   */
  newerFor(board: string, version: string | null): NewFirmware | null {
    const release = this.#release;
    if (!release || !version || !isNewer(release.version, version) || !Object.hasOwn(release.builds, board)) return null;
    const notes = release.notes.filter((note) => note.text && isNewer(note.version, version));
    return { version: release.version, notes, page: release.page };
  }

  /**
   * Get the newest firmware as files to install with the cable.
   * @returns The files, or null if there is no release
   */
  forCable(): CableFirmware | null {
    if (!this.#release) return null;
    const { version, cableFiles } = this.#release;
    const files = Object.entries(cableFiles).map(([board, url]) => ({ board, url, ...BOARDS[board]! }));
    return files.length ? { version, files } : null;
  }

  /** Get the file to install with the cable. Browsers can't read it from GitHub themselves. */
  async cableFile(board: string): Promise<Buffer> {
    const files = this.#release?.cableFiles ?? {};
    if (!Object.hasOwn(files, board)) throw new HttpError(404, "There is no firmware for this board.");
    return downloadFirmware(files[board]!);
  }

  /** Get the newest firmware for a board. Downloads it if it isn't here yet. */
  async get(board: string): Promise<Build> {
    const found = this.#release?.builds[board];
    if (!found) throw new HttpError(404, "There is no new firmware for this stick.");
    const { url, ...build } = found;
    if (!existsSync(this.path(build.sha256))) {
      let busy = this.#downloads.get(build.sha256);
      if (!busy) {
        busy = this.#download(url, build).finally(() => this.#downloads.delete(build.sha256));
        this.#downloads.set(build.sha256, busy);
      }
      await busy;
    }
    return build;
  }

  async #download(url: string, build: Build): Promise<void> {
    const data = await downloadFirmware(url);
    if (data.length !== build.size || createHash("sha256").update(data).digest("hex") !== build.sha256) {
      throw new HttpError(502, "The firmware arrived damaged. Try again.");
    }
    const path = this.path(build.sha256);
    writeFileSync(`${path}.part`, data);
    renameSync(`${path}.part`, path);
  }

  path(sha256: string): string {
    return join(this.#dir, sha256);
  }

  /** Delete the files that aren't needed anymore. */
  clean(inUse: string[]): void {
    const keep = new Set([...inUse, ...Object.values(this.#release?.builds ?? {}).map((build) => build.sha256)]);
    for (const name of readdirSync(this.#dir)) {
      if (!keep.has(name.replace(/\.part$/, ""))) rmSync(join(this.#dir, name), { force: true });
    }
  }
}
