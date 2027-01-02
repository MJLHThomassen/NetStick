import type { DatabaseSync } from "node:sqlite";
import { BOARDS } from "./boards.ts";
import { HttpError } from "./errors.ts";
import type { CableFirmware, NewFirmware } from "./types.ts";
import { isNewer } from "./versions.ts";

/** GitHub allows 60 requests per hour. */
const CHECK_MS = 2 * 60 * 1000;
const MAX_FIRMWARE_BYTES = 16 * 1024 * 1024;
const MAX_NOTES = 20;

/** The firmware for one type of board. The sticks download it from GitHub themselves. */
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
  builds: Record<string, Build>;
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

async function download(url: string): Promise<Response> {
  const response = await fetch(url, { headers: { "User-Agent": "NetStick" }, signal: AbortSignal.timeout(60_000) });
  if (!response.ok) throw new Error(`${new URL(url).host} answered ${response.status}`);
  return response;
}

/** Read firmware.json of a release. */
function buildsFrom(json: unknown, version: string, assets: GitHubRelease["assets"]): Release["builds"] {
  const { version: fileVersion, boards } = Object(json);
  if (fileVersion !== version) throw new Error("firmware.json is for another version");
  const builds: Release["builds"] = {};
  for (const [board, value] of Object.entries(Object(boards))) {
    const { file, size, sha256, signature } = Object(value);
    const isValid =
      assets.some((asset) => asset.name === file) && Number.isInteger(size) && size > 0 && size <= MAX_FIRMWARE_BYTES && /^[0-9a-f]{64}$/.test(sha256) &&
      typeof signature === "string" && signature.length <= 1000;
    if (!isValid) throw new Error(`firmware.json has a mistake for ${board}`);
    builds[board] = { version, size, sha256, signature };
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

/** Finds new firmware on GitHub. */
export class Firmware {
  #db: DatabaseSync;
  #url: string;
  #release: Release | null;
  #checkedAt = 0;
  #check: Promise<void> | null = null;

  /** @param url The list of releases on GitHub. With an empty text the server doesn't look for firmware. */
  constructor(db: DatabaseSync, url: string) {
    this.#db = db;
    this.#url = url;
    const saved = db.prepare("SELECT value FROM settings WHERE key = 'firmware'").get();
    this.#release = url && saved ? JSON.parse(String(saved.value)) : null;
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
   * Get the newest version.
   * @returns The version, or null if we don't know it
   */
  version(): string | null {
    return this.#release?.version ?? null;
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
   * Get the changes in the newest versions.
   * @returns The versions, newest first
   */
  notes(): Release["notes"] {
    return this.#release?.notes ?? [];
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
    try {
      return Buffer.from(await (await download(files[board]!)).arrayBuffer());
    } catch {
      throw new HttpError(502, "The server can't download the firmware from GitHub. Check its internet connection and try again.");
    }
  }

  /** Describe the newest firmware for a board. */
  build(board: string): Build {
    const build = this.#release?.builds[board];
    if (!build) throw new HttpError(404, "There is no new firmware for this stick.");
    return build;
  }
}
