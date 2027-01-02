// The web page of the mock stick, and the window with its screen.
// The page is the one of the real stick, so the API is the same as in firmware/components/web_page.
import { timingSafeEqual } from "node:crypto";
import { createReadStream, readFileSync, statSync } from "node:fs";
import { createServer, type IncomingMessage, type Server, type ServerResponse } from "node:http";
import { readHostname, readScreen } from "../../src/stick-settings.ts";
import type { SimStick } from "../sim-stick.ts";
import type { Assets } from "./assets.ts";
import { openInBrowser } from "./browser.ts";
import { Drive, PageError } from "./drive.ts";
import { startLiveLogs } from "./live-logs.ts";
import { MockScreen, type ScreenState } from "./screen.ts";

const FIRST_PORT = 8090;
const LAST_PORT = 8190;
const ACCESS_SECONDS = 60;
const PAIRING_MS = 5 * 60 * 1000;
const PRESS_MS = 1500;
const RESET_MS = 5000;
/** The window sends every 200 ms that the button is held. */
const BUTTON_LOST_MS = 1000;
const MAX_UPLOAD = 256 * 1024 * 1024;
const MAX_NAME_BYTES = 128;
const WIFI = "Mock Wi-Fi";
const SIGNAL = -52;

const TYPES: Record<string, string> = {
  html: "text/html; charset=utf-8", css: "text/css", js: "text/javascript", md: "text/plain; charset=utf-8", woff2: "font/woff2",
  mp3: "audio/mpeg", wav: "audio/wav", ogg: "audio/ogg", oga: "audio/ogg", opus: "audio/ogg", m4a: "audio/mp4", aac: "audio/aac", flac: "audio/flac", weba: "audio/webm",
  mp4: "video/mp4", m4v: "video/mp4", mov: "video/mp4", webm: "video/webm", ogv: "video/ogg",
};
const typeOf = (path: string): string | undefined => TYPES[path.slice(path.lastIndexOf(".") + 1).toLowerCase()];

type Json = Record<string, unknown>;
interface Request {
  url: URL;
  headers: IncomingMessage["headers"];
  body: Buffer;
  json: Json;
  response: ServerResponse;
}
/** Gives the JSON to answer with, or undefined if the answer is already sent. */
type Handler = (request: Request) => unknown;

interface Send {
  state: "none" | "waiting" | "sending" | "done" | "failed";
  path: string;
  message: string;
  exists: boolean;
  sent: number;
  total: number;
}

export class StickPage {
  #stick: SimStick;
  #drive: Drive;
  #assets: Assets;
  #screen: MockScreen | null;
  #startedAt = Date.now();
  #accessUntil = 0;
  #pairingUntil = 0;
  #send: Send = { state: "none", path: "", message: "", exists: false, sent: 0, total: 0 };
  #buttonTimer: NodeJS.Timeout | undefined;
  /** Every press can reset the stick only once. */
  #isReset = false;
  #server: Server = createServer((request, response) => void this.#handle(request, response));

  constructor(stick: SimStick, assets: Assets) {
    this.#stick = stick;
    this.#assets = assets;
    this.#drive = new Drive(stick);
    startLiveLogs(this.#server, stick);
    this.#screen = this.#makeScreen();
  }

  #makeScreen(): MockScreen | null {
    return this.#assets.screen && new MockScreen(new Uint8Array(this.#assets.screen));
  }

  get hasScreen(): boolean {
    return this.#screen !== null;
  }

  /**
   * Start the web server. Only this computer can open the page.
   * @returns The address
   */
  async start(): Promise<string> {
    for (let port = FIRST_PORT; port <= LAST_PORT; port++) {
      const error = await new Promise<NodeJS.ErrnoException | null>((resolve) => {
        this.#server.once("error", resolve);
        this.#server.listen(port, "127.0.0.1", () => {
          this.#server.off("error", resolve);
          resolve(null);
        });
      });
      if (!error) {
        this.#stick.port = port;
        return `http://127.0.0.1:${port}`;
      }
      if (error.code !== "EADDRINUSE" && error.code !== "EACCES") throw error;
    }
    throw new Error(`Ports ${FIRST_PORT} to ${LAST_PORT} are all in use.`);
  }

  stop(): void {
    clearTimeout(this.#buttonTimer);
    this.#server.close();
    this.#server.closeAllConnections();
  }

  async #handle(message: IncomingMessage, response: ServerResponse): Promise<void> {
    try {
      // Another website could use its own name for this computer, to read the answers.
      const port = this.#stick.port;
      if (message.headers.host !== `127.0.0.1:${port}` && message.headers.host !== `localhost:${port}`) throw new PageError(403, "This address is not allowed.");
      const url = new URL(message.url ?? "/", "http://stick");
      const handler = this.#find(message.method ?? "GET", url.pathname, message.headers);
      const body = await receive(message);
      const answer = await handler({ url, headers: message.headers, body, json: message.method === "POST" ? parse(message, body) : {}, response });
      if (answer !== undefined) sendJson(response, 200, answer);
    } catch (error) {
      if (response.headersSent) return void response.destroy();
      const isKnown = error instanceof PageError;
      if (!isKnown) console.error(error);
      sendJson(response, isKnown ? error.status : 500, { error: isKnown ? error.message : "Something went wrong." });
    }
  }

  #find(method: string, path: string, headers: IncomingMessage["headers"]): Handler {
    const route = `${method} ${path}`;
    const open = this.#openRoutes[route];
    if (open) return open;
    const locked = this.#lockedRoutes[route];
    if (locked) {
      if (!this.#hasKey(headers)) throw new PageError(401, "Press the button on the stick first.");
      return locked;
    }
    if (method === "GET" && !path.startsWith("/api/")) return ({ response }) => this.#sendPage(path, response);
    throw new PageError(404, "This page doesn't exist.");
  }

  /** Everyone can use these. */
  #openRoutes: Record<string, Handler> = {
    "GET /api/status": ({ headers }) => this.#status(this.#hasKey(headers)),
    "POST /api/access": ({ json }) => this.#giveAccess(json.code),
    "GET /api/networks": () => [{ ssid: WIFI, rssi: SIGNAL, open: false }],
    "POST /api/setup": () => {
      throw new PageError(400, "A mock stick uses the network of this computer.");
    },
    "POST /api/pair": ({ json, headers }) => this.#pair(json, headers),
    "GET /api/media": (request) => this.#sendMedia(request),
    "GET /mock/screen": ({ response }) => this.#sendScreen(response),
    "POST /mock/open": async () => ({ isOpen: await openInBrowser(`http://127.0.0.1:${this.#stick.port}`) }),
    "POST /mock/button": ({ json }) => this.#useButton(Number(json.held), json.released === true),
  };

  /** These need the key. */
  #lockedRoutes: Record<string, Handler> = {
    "GET /api/files": ({ response }) => {
      const entries = this.#drive.list();
      const lines = [...entries, { count: entries.length }].map((line) => `${JSON.stringify(line)}\n`);
      sendData(response, "application/x-ndjson", Buffer.from(lines.join("")));
    },
    "GET /api/file": ({ url, response }) => sendData(response, "application/octet-stream", readFileSync(this.#drive.find(url.searchParams.get("path")))),
    "PUT /api/file": ({ url, body }) => this.#change(() => this.#drive.save(url.searchParams.get("path"), body)),
    "POST /api/folder": ({ json }) => this.#change(() => this.#drive.makeFolder(json.path)),
    "POST /api/move": ({ json }) => this.#change(() => this.#drive.move(json.from, json.to)),
    "POST /api/delete": ({ json }) => this.#change(() => this.#drive.remove(json.path)),
    "POST /api/take": () => this.#change(() => {}),
    "POST /api/reconnect": () => this.#change(() => {}),
    "POST /api/send": ({ json }) => this.#startSend(json.path, json.replace === true),
    "POST /api/sync": () => {
      this.#stick.wake();
      return {};
    },
    "POST /api/name": ({ json }) => {
      if (!this.#stick.isAlone) throw new PageError(400, "The name comes from the server. Change it there.");
      const name = typeof json.name === "string" ? json.name : "";
      if (Buffer.byteLength(name) > MAX_NAME_BYTES) throw new PageError(400, "This name is too long.");
      this.#stick.changeSettings({ name });
      return {};
    },
    "POST /api/disconnect": () => this.#change(() => void this.#stick.disconnect()),
    "POST /api/hostname": ({ json }) => {
      const hostname = readHostname(json.hostname);
      if (hostname === null) throw new PageError(400, "Use only letters, numbers and dashes, and at most 32 of them.");
      this.#stick.changeSettings({ hostname });
      this.#screen = this.#makeScreen(); // a real stick restarts now
      return {};
    },
    "POST /api/screen": ({ json }) => {
      const screen = readScreen(json);
      if (!screen) throw new PageError(400, "The stick can't save this.");
      this.#stick.changeSettings({ screen });
      return {};
    },
    "GET /api/logs": ({ url, response }) => {
      const { logs } = this.#stick;
      const after = Number(url.searchParams.get("after"));
      // The numbers start again after the stick was unplugged. Then the page needs all lines.
      const isOld = after > (logs.at(-1)?.id ?? 0);
      const lines = logs.filter(({ id }) => isOld || id > after).map((line) => `${JSON.stringify(line)}\n`);
      sendData(response, "application/x-ndjson", Buffer.from(lines.join("")));
    },
    "GET /api/logs/all": ({ response }) => {
      const lines = this.#stick.logs.map(({ level, part, text }) => `${level.charAt(0).toUpperCase()} (0) ${part}: ${text}\n`);
      sendData(response, "text/plain; charset=utf-8", Buffer.from(lines.join("")));
    },
    "GET /api/firmware": () => {
      if (!this.#stick.availableFirmware) throw new PageError(404, "There is no new firmware.");
      return this.#stick.availableFirmware;
    },
    "POST /api/firmware/check": () => {
      this.#stick.checkFirmware().catch(() => {}); // the page works without it
      return {};
    },
    "POST /api/firmware/update": ({ json }) => {
      const version = this.#stick.availableFirmware?.version;
      if (!version || version !== json.version) throw new PageError(409, "There is another version now. Try again.");
      void this.#stick.startUpdate();
      return {};
    },
    "GET /api/screen/picture": ({ url, response }) => {
      if (!this.#screen) throw new PageError(404, "This mock stick has no screen.");
      const pixels = this.#screen.drawPreview(url.searchParams.get("page") ?? "", url.searchParams.get("upright") === "1", this.#screenState());
      if (!pixels) throw new PageError(404, "This page has nothing to show now.");
      sendData(response, "application/octet-stream", pixels);
    },
  };

  #hasKey(headers: IncomingMessage["headers"]): boolean {
    return isSame(headers.authorization ?? "", `Bearer ${this.#stick.accessKey}`);
  }

  // ---- The page

  #sendPage(path: string, response: ServerResponse): void {
    if (path === "/mock") return sendData(response, TYPES.html!, this.#assets.window);
    const name = path === "/" ? "/index.html" : path;
    const data = this.#assets.page[name];
    if (!data) throw new PageError(404, "This page doesn't exist.");
    // A new hostname doesn't change the address of a mock stick. The "?" makes the browser load the page again.
    const address = `http://127.0.0.1:${this.#stick.port}/?restarted`;
    const isRestart = name === "/restart.js";
    sendData(response, typeOf(name) ?? "application/octet-stream", isRestart ? Buffer.from(data.toString().replace("http://${hostname}.local/", address)) : data);
  }

  #status(hasAccess: boolean): Json {
    const { settings, syncState, syncedAt } = this.#stick;
    const files = this.#drive.list();
    return {
      state: syncState === "no_answer" ? "pairing" : syncState,
      message: this.#stick.message,
      synced: secondsSince(syncedAt),
      progress: this.#stick.progress,
      name: settings.name,
      server: this.#stick.server,
      newServer: "",
      encrypted: this.#stick.server.startsWith("https://"),
      mayPair: this.#mayPair(),
      setup: false,
      ssid: WIFI,
      wifiError: "",
      hostname: settings.hostname,
      setupName: "",
      ip: `127.0.0.1:${this.#stick.port}`,
      rssi: SIGNAL,
      storage: "folder on this computer",
      storageOk: true,
      machine: true,
      driveInUse: false,
      driveAway: syncState === "updating",
      filesVersion: checksum(JSON.stringify(files)),
      space: { total: this.#stick.capacity, free: this.#stick.freeBytes },
      board: "Mock stick",
      firmware: this.#stick.firmware,
      uptime: secondsSince(this.#startedAt),
      ...(this.#screen && { screen: settings.screen }),
      access: hasAccess,
      ...(hasAccess && { conflicts: this.#stick.conflict ? [this.#stick.conflict] : [], send: this.#send, update: this.#updateStatus() }),
    };
  }

  #updateStatus(): Json {
    const { firmwareState, newVersion, firmwareError } = this.#stick;
    return { state: firmwareState, version: newVersion, part: 0, message: firmwareError };
  }

  #giveAccess(code: unknown): Json {
    const hasCode = typeof code === "string" && this.#stick.useOpenCode(code) !== null;
    if (!hasCode) {
      if (Date.now() >= this.#accessUntil) throw new PageError(403, "Press the button on the stick first.");
      this.#accessUntil = 0; // every press is for one browser
      this.#screen?.showAccess(0);
    }
    return { key: this.#stick.accessKey };
  }

  #mayPair(): boolean {
    // Without a server, others must not be able to connect the stick to theirs.
    const needsServer = !this.#stick.paired && !this.#stick.isAlone;
    return needsServer || this.#stick.syncState === "removed" || Date.now() < this.#pairingUntil;
  }

  async #pair({ server, code }: Json, headers: IncomingMessage["headers"]): Promise<Json> {
    if (!this.#mayPair() && !this.#hasKey(headers)) throw new PageError(403, "Press the button on the stick first.");
    if (typeof server !== "string" || !server.trim()) throw new PageError(400, "Enter the address of your server, for example 192.168.1.10:7842");
    if (typeof code !== "string" || !code.trim()) throw new PageError(400, "Enter the pairing code from the dashboard.");
    try {
      await this.#stick.pair(code.trim(), server);
    } catch (error) {
      const isLost = error instanceof TypeError || error instanceof SyntaxError;
      throw new PageError(400, isLost ? "The stick can't reach the server." : (error as Error).message);
    }
    this.#pairingUntil = 0;
    return {};
  }

  /** Change the drive, if the sync isn't using it. */
  #change(change: () => void): Json {
    if (this.#stick.syncState === "updating") throw new PageError(503, "The stick is syncing with the server.");
    change();
    this.#stick.reportOwnFiles().catch(() => {});
    return {};
  }

  #startSend(name: unknown, canReplace: boolean): Json {
    const total = statSync(this.#drive.find(name)).size;
    const path = String(name);
    if (this.#send.state === "sending") throw new PageError(503, "The stick is still sending another file.");
    this.#send = { state: "sending", path, message: "", exists: false, sent: 0, total };
    void this.#sendToServer(path, canReplace);
    return {};
  }

  async #sendToServer(path: string, canReplace: boolean): Promise<void> {
    try {
      const response = await this.#stick.putOnServer(path, canReplace);
      if (response.ok) {
        this.#send = { ...this.#send, state: "done", sent: this.#send.total };
        this.#stick.wake();
        return;
      }
      const { error } = (await response.json().catch(() => ({}))) as { error?: string };
      this.#send = { ...this.#send, state: "failed", message: error ?? `The server answered ${response.status}.`, exists: response.status === 409 };
    } catch {
      this.#send = { ...this.#send, state: "failed", message: "The stick can't reach the server." };
    }
  }

  /** Send a part of a sound or video. A player can't send the key in a header, so it has a cookie. */
  #sendMedia({ url, headers, response }: Request): void {
    const cookie = /(?:^|;\s*)key=([^;]*)/.exec(headers.cookie ?? "")?.[1] ?? "";
    if (!this.#hasKey(headers) && !isSame(cookie, this.#stick.accessKey)) throw new PageError(401, "Press the button on the stick first.");
    const full = this.#drive.find(url.searchParams.get("path"));
    const type = typeOf(full);
    if (!type || !/^(audio|video)/.test(type)) throw new PageError(400, "This is not a sound or video.");

    const { size } = statSync(full);
    const [, first, last] = /^bytes=(\d*)-(\d*)$/.exec(headers.range ?? "") ?? [];
    const hasRange = Boolean(first || last);
    const start = first ? Number(first) : last ? Math.max(0, size - Number(last)) : 0;
    const end = first && last ? Math.min(Number(last), size - 1) : size - 1;
    if (hasRange && start > end) return void response.writeHead(416).end();
    response.writeHead(hasRange ? 206 : 200, {
      "content-type": type,
      "content-length": end - start + 1,
      "accept-ranges": "bytes",
      "cache-control": "no-store",
      "x-content-type-options": "nosniff",
      ...(hasRange && { "content-range": `bytes ${start}-${end}/${size}` }),
    });
    if (size === 0) return void response.end();
    createReadStream(full, { start, end }).on("error", () => response.destroy()).pipe(response);
  }

  // ---- The window

  #screenState(): ScreenState {
    const stick = this.#stick;
    const files = this.#drive.list().filter((entry) => "own" in entry);
    const newest = files.reduce<(typeof files)[number] | null>((best, file) => (!best || file.version > best.version ? file : best), null);
    const slash = newest?.path.lastIndexOf("/") ?? -1;
    return {
      settings: stick.settings.screen,
      signal: SIGNAL,
      wifi: WIFI,
      hostname: stick.settings.hostname,
      ip: `127.0.0.1:${stick.port}`,
      sync: stick.syncState,
      server: stick.server,
      name: stick.settings.name,
      secondsSinceSync: secondsSince(stick.syncedAt),
      conflict: stick.conflict ?? "",
      isUpdating: stick.syncState === "updating",
      isFull: stick.isFull,
      totalBytes: stick.capacity,
      freeBytes: stick.freeBytes,
      downloaded: stick.progress.done,
      toDownload: stick.progress.total,
      fileCount: files.length,
      newestFile: {
        name: newest?.path.slice(slash + 1) ?? "",
        folder: newest?.path.slice(0, Math.max(0, slash)) ?? "",
        date: newest ? statSync(this.#drive.find(newest.path)).mtime.toLocaleDateString("en-GB", { day: "numeric", month: "short", year: "numeric" }) : "",
      },
      firmware: { state: stick.firmwareState, version: stick.newVersion },
    };
  }

  #sendScreen(response: ServerResponse): void {
    if (!this.#screen) throw new PageError(404, "This mock stick has no screen.");
    const { name, screen } = this.#stick.settings;
    response.setHeader("x-turn", screen.turn);
    response.setHeader("x-name", encodeURIComponent(name));
    sendData(response, "application/octet-stream", this.#screen.draw(this.#screenState()));
  }

  /**
   * Use the button of the stick.
   * @param held How long it is pressed, in milliseconds
   */
  #useButton(held: number, isReleased: boolean): Json {
    clearTimeout(this.#buttonTimer);
    if (isReleased) {
      this.#screen?.setResetCountdown(0);
      this.#isReset = false;
      if (held < PRESS_MS) this.#press();
    } else if (held >= RESET_MS) {
      if (!this.#isReset) this.#reset();
      this.#isReset = true;
    } else if (held >= PRESS_MS) {
      this.#screen?.setResetCountdown(Math.floor((RESET_MS - held) / 1000) + 1);
      this.#buttonTimer = setTimeout(() => this.#screen?.setResetCountdown(0), BUTTON_LOST_MS);
    }
    return {};
  }

  #press(): void {
    this.#accessUntil = Date.now() + ACCESS_SECONDS * 1000;
    this.#pairingUntil = Date.now() + PAIRING_MS;
    this.#screen?.showAccess(ACCESS_SECONDS);
    this.#stick.wake();
  }

  #reset(): void {
    this.#stick.reset();
    this.#accessUntil = 0;
    this.#pairingUntil = 0;
    this.#screen = this.#makeScreen();
  }
}

const secondsSince = (time: number | null): number => (time === null ? -1 : Math.floor((Date.now() - time) / 1000));

function checksum(text: string): number {
  let sum = 0;
  for (let i = 0; i < text.length; i++) sum = (sum * 31 + text.charCodeAt(i)) >>> 0;
  return sum;
}

function isSame(text: string, secret: string): boolean {
  const [a, b] = [Buffer.from(text), Buffer.from(secret)];
  return a.length === b.length && timingSafeEqual(a, b);
}

async function receive(message: IncomingMessage): Promise<Buffer> {
  const parts: Buffer[] = [];
  let size = 0;
  for await (const part of message as AsyncIterable<Buffer>) {
    size += part.length;
    if (size > MAX_UPLOAD) throw new PageError(507, "There is not enough room on the stick.");
    parts.push(part);
  }
  return Buffer.concat(parts);
}

/** Read the JSON of a request. Other websites can't send this type without asking first. */
function parse(message: IncomingMessage, body: Buffer): Json {
  if (!message.headers["content-type"]?.startsWith("application/json")) throw new PageError(400, "This is not JSON.");
  try {
    return Object(JSON.parse(body.toString())) as Json;
  } catch {
    throw new PageError(400, "This is not JSON.");
  }
}

function sendData(response: ServerResponse, type: string, data: Buffer): void {
  response.writeHead(200, { "content-type": type, "content-length": data.length, "cache-control": "no-store", "x-content-type-options": "nosniff" }).end(data);
}

const sendJson = (response: ServerResponse, status: number, value: unknown): void => {
  response.writeHead(status, { "content-type": "application/json", "cache-control": "no-store" }).end(JSON.stringify(value));
};
