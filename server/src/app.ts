import { randomBytes } from "node:crypto";
import { createReadStream, existsSync, readFileSync, rmSync } from "node:fs";
import { isIP } from "node:net";
import { fileURLToPath } from "node:url";
import { Readable, Transform } from "node:stream";
import { TLSSocket } from "node:tls";
import cookie from "@fastify/cookie";
import websocket from "@fastify/websocket";
import fastifyStatic from "@fastify/static";
import Fastify, { type FastifyInstance, type FastifyReply, type FastifyRequest } from "fastify";
import { cleanStickServer, findLanAddress } from "./addresses.ts";
import { Auth, FailureLimiter } from "./auth.ts";
import type { Config } from "./config.ts";
import { listFolders, makeFolder } from "./data-folder.ts";
import { openDatabase } from "./db.ts";
import { HttpError } from "./errors.ts";
import { FirmwareUpdates } from "./firmware-updates.ts";
import { Firmware } from "./firmware.ts";
import { formatBytes } from "./format.ts";
import { Library, type UploadLimits } from "./library.ts";
import { Log, type LogFilter, printTo, timeText } from "./log.ts";
import { checkStickPath } from "./names.ts";
import { checkStick } from "./pairing.ts";
import { sendFile } from "./send-file.ts";
import { StickCopies } from "./stick-copies.ts";
import { StickTasks } from "./stick-tasks.ts";
import { Sticks } from "./sticks.ts";
import { readHostname, readScreen } from "./stick-settings.ts";
import { isThisComputer, savedWifiNetworks } from "./wifi-networks.ts";
import type { DataFolder, OwnFile, ScreenSettings, Selection, StickSettings } from "./types.ts";

const DAY_MS = 24 * 60 * 60 * 1000;
/** The longest time that a stick can wait for something to do. */
const MAX_WAIT_SECONDS = 25;
/** Open the page of a stick without a code if the stick doesn't answer within this time. */
const OPEN_PAGE_MS = 5000;
const SESSION_COOKIE = "netstick_session";
const VERSION: string = JSON.parse(readFileSync(new URL("../package.json", import.meta.url), "utf8")).version;
const MOCK_STICK = new URL("../dist-mock/mock-stick.mjs", import.meta.url);
/** The built dashboard. */
const DASHBOARD_DIR = fileURLToPath(new URL("../dist", import.meta.url));

declare module "fastify" {
  interface FastifyRequest {
    stickId: number;
  }
  interface FastifyInstance {
    netstickLog: Log;
  }
}

type Fields = Record<string, unknown>;

function idFrom(value: unknown): number {
  const id = typeof value === "string" ? Number(value) : value;
  if (typeof id !== "number" || !Number.isSafeInteger(id) || id < 1) throw new HttpError(400, "Invalid id.");
  return id;
}

/**
 * Read the id of a parent folder.
 * @returns The id, or null for the top of the library
 */
const parentFrom = (value: unknown): number | null =>
  value === null || value === "" || value === "null" ? null : idFrom(value);

const body = (request: FastifyRequest): Fields =>
  typeof request.body === "object" && request.body !== null ? (request.body as Fields) : {};

const shortText = (value: unknown, max = 200): string | null =>
  typeof value === "string" && value.trim() ? value.trim().slice(0, max) : null;

const byteCount = (value: unknown): number | null =>
  typeof value === "number" && Number.isSafeInteger(value) && value >= 0 ? value : null;

function idList(value: unknown): number[] {
  if (Array.isArray(value) && value.every((id) => Number.isSafeInteger(id))) return value;
  throw new HttpError(400, "The list of files is not valid.");
}

const selectionFrom = ({ root, folderIds, fileIds }: Fields): Selection => ({
  root: root === true,
  folderIds: idList(folderIds),
  fileIds: idList(fileIds),
});

/** Read an uploaded file from a request. */
function uploadFrom(request: FastifyRequest, maxBytes: number): [Readable, UploadLimits] {
  if (request.headers["content-type"] !== "application/octet-stream") {
    throw new HttpError(415, "The content type must be application/octet-stream.");
  }
  const length = request.headers["content-length"];
  return [
    (request.body as Readable | undefined) ?? Readable.from([]),
    { maxBytes, expectedBytes: length === undefined ? undefined : Number(length) },
  ];
}

function screenFrom(value: unknown): ScreenSettings {
  const screen = readScreen(value);
  if (!screen) throw new HttpError(400, "The screen settings are not valid.");
  return screen;
}

/** Read the port of the page of a stick. Only a mock stick sends it. */
function portFrom(value: unknown): number {
  if (Number.isInteger(value) && (value as number) > 0 && (value as number) < 65536) return value as number;
  throw new HttpError(400, "The port is not valid.");
}

function hostnameFrom(value: unknown): string {
  const hostname = readHostname(value);
  if (hostname === null) throw new HttpError(400, "Use letters, numbers and dashes, at most 32. It can't start or end with a dash.");
  return hostname;
}

/**
 * Read which bytes of a file a stick asks for, for example "bytes=500-".
 * @returns The first byte. This is 0 if the stick wants the whole file.
 */
function startSending(request: FastifyRequest, reply: FastifyReply, size: number): number {
  reply.header("Accept-Ranges", "bytes");
  const from = /^bytes=(\d+)-$/.exec(request.headers.range ?? "")?.[1];
  const start = Number(from ?? 0);
  if (from !== undefined && start >= size) {
    reply.header("Content-Range", `bytes */${size}`);
    throw new HttpError(416, "The range is past the end of the file.");
  }
  if (from !== undefined) reply.code(206).header("Content-Range", `bytes ${start}-${size - 1}/${size}`);
  reply.header("Content-Length", size - start).type("application/octet-stream");
  return start;
}

/** Create a stream for a file, and count the bytes that are sent. */
function countedStream(path: string, start: number, onSent: (bytes: number) => void): Transform {
  const counter = new Transform({
    transform(part: Buffer, _encoding, done) {
      onSent(part.length);
      done(null, part);
    },
  });
  const content = createReadStream(path, { start });
  content.on("error", (error) => counter.destroy(error));
  counter.on("close", () => content.destroy());
  return content.pipe(counter);
}

/** Read the list of own files that a stick sends, with one JSON object per line. */
function ownFilesFrom(text: unknown): { files: OwnFile[]; more: number } {
  const invalid = new HttpError(400, "The list of files is not valid.");
  let lines: Fields[];
  try {
    lines = String(text).trimEnd().split("\n").map((line) => Object(JSON.parse(line)));
  } catch {
    throw invalid;
  }
  // The last line has the number of files, so we can see if the list is complete.
  const end = lines.pop()!;
  const files = lines.map(({ path, size }) => {
    const bytes = byteCount(size);
    if (typeof path !== "string" || !path || path.length > 1000 || bytes === null) throw invalid;
    return { path, size: bytes };
  });
  if (end.files !== files.length) throw invalid;
  return { files, more: byteCount(end.more) ?? 0 };
}

/** Refuse a websocket from another website. Browsers don't protect websockets like other requests. */
async function checkOrigin({ headers }: FastifyRequest): Promise<void> {
  if (!URL.canParse(headers.origin ?? "") || new URL(headers.origin!).host !== headers.host) throw new HttpError(403, "This is another website.");
}

/** Read the filter for the log from an address. */
function logFilterFrom(query: Record<string, string>): LogFilter {
  const number = (value: string | undefined, other: number) => (value ? idFrom(value) : other);
  const levels = query.levels?.split(",") ?? ["info", "warning", "error"];
  return {
    levels: levels.filter((level) => level === "info" || level === "warning" || level === "error"),
    from: number(query.from, 0),
    to: number(query.to, Number.MAX_SAFE_INTEGER),
    search: query.search ?? "",
    sortBy: query.sort === "level" ? "level" : "time",
    ascending: query.ascending === "1",
    limit: Math.min(number(query.limit, 200), 10_000),
  };
}

export async function buildApp(
  config: Config,
  options: {
    logger?: boolean;
    /** The file for the log. Without it, the log goes to the output. */
    logFile?: string;
    /** Gets a new setup code, or null if it is not needed anymore. */
    announceSetupCode: (code: string | null) => void;
    /** The certificate of our own https address. Leave it out if there is none. */
    certificate?: string;
    /** The folder for the data. Leave `move` out if it can't change in the dashboard. */
    dataFolder?: DataFolder & { move?: (path: unknown) => Promise<void> };
  },
): Promise<FastifyInstance> {
  const db = openDatabase(config.dataDir);
  const log = new Log(db, options.logger ? printTo(options.logFile) : undefined);
  const auth = new Auth(db, (code) => {
    if (code) log.info("Account", "NetStick has no password yet. Open the dashboard and enter the setup code.");
    options.announceSetupCode(code);
  });
  const library = new Library(db, config.dataDir, log);
  const firmware = new Firmware(db, config.firmwareUrl);
  const updates = new FirmwareUpdates(db, log);
  const sticks = new Sticks(db, library, firmware, updates, config.pollSeconds, log);
  const tasks = new StickTasks();
  const copies = new StickCopies();
  const loginFailures = new FailureLimiter();
  const pairFailures = new FailureLimiter();

  const app = Fastify({
    logger: options.logger ? { level: "warn", stream: log } : false,
    trustProxy: (_address, hop) => hop < config.trustProxyHops,
    bodyLimit: 64 * 1024,
  });
  const cleanTrash = () => {
    library.emptyTrash(Date.now() - 30 * DAY_MS);
    sticks.emptyTrash(Date.now() - DAY_MS);
    copies.clean();
    log.clean();
  };
  cleanTrash();
  let firmwareProblem = "";
  let newestFirmware = firmware.version();
  /** Look for new firmware. Without internet everything else keeps working, so only log the error, and only once. */
  const checkFirmware = async () => {
    try {
      await firmware.check();
      firmwareProblem = "";
      const version = firmware.version();
      if (version && version !== newestFirmware) log.info("Firmware", `Found firmware ${version} on GitHub`);
      newestFirmware = version;
    } catch (error) {
      const problem = `Can't look for new firmware: ${(error as Error).message}`;
      if (problem !== firmwareProblem) log.warning("Firmware", problem);
      firmwareProblem = problem;
    }
  };
  void checkFirmware();
  const trashTimer = setInterval(() => {
    cleanTrash();
    void checkFirmware();
  }, 60 * 60 * 1000).unref();
  const onlineTimer = setInterval(() => sticks.logOnline(), 5000).unref();
  app.addHook("onListen", async () => log.info("Server", `NetStick ${VERSION} started`));
  // Sticks can wait for an answer. Stop that, or the server can't close.
  app.addHook("preClose", async () => tasks.stop());
  app.addHook("onClose", () => {
    clearInterval(trashTimer);
    clearInterval(onlineTimer);
    log.info("Server", "NetStick stopped");
    db.close();
  });
  await app.register(cookie);
  await app.register(websocket, { options: { maxPayload: 1024 } }); // the dashboard only listens
  app.decorateRequest("stickId", 0);
  app.decorate("netstickLog", log);

  // Stream uploads to disk, they can be too large for memory.
  app.addContentTypeParser("application/octet-stream", (_request, payload, done) => done(null, payload));

  app.addHook("onSend", async (_request, reply) => {
    reply.header("X-Content-Type-Options", "nosniff");
    reply.header("Referrer-Policy", "no-referrer");
    if (reply.hasHeader("Content-Security-Policy")) return;
    reply.header(
      "Content-Security-Policy",
      "default-src 'self'; img-src 'self' blob: data:; object-src 'none'; base-uri 'none'; form-action 'self'; frame-ancestors 'none'",
    );
  });

  app.setErrorHandler((error: Error & { statusCode?: number }, request, reply) => {
    if (error instanceof HttpError && error.status >= 500) log.warning("Server", error.message);
    if (error instanceof HttpError) return reply.code(error.status).send({ error: error.message, ...error.details });
    if (error.statusCode && error.statusCode < 500) return reply.code(error.statusCode).send({ error: error.message });
    if (request.raw.destroyed) {
      log.warning("Server", "The connection was lost while receiving a file");
      return reply.code(400).send({ error: "The connection was lost." });
    }
    log.error("Server", error);
    return reply.code(500).send({ error: "Something went wrong. You can find the details in the logs." });
  });
  app.setNotFoundHandler((_request, reply) => reply.code(404).send({ error: "Not found." }));

  // The tests don't need the dashboard, so it doesn't have to be built.
  if (existsSync(DASHBOARD_DIR)) {
    await app.register(fastifyStatic, {
      root: DASHBOARD_DIR,
      cacheControl: false,
      setHeaders(reply, path) {
        // The names of the assets change with each build. The page itself has to be checked for a new version.
        reply.header("Cache-Control", /[\\/]assets[\\/]/.test(path) ? "public, max-age=31536000, immutable" : "no-cache");
      },
    });
  }
  app.get("/api/health", async () => ({ ok: true }));

  /** Get a stick that can do something for us now. */
  const askable = (id: number) => {
    const stick = sticks.get(id);
    if (!stick.device) throw new HttpError(409, "The stick didn't send its settings yet. Try again in a moment.");
    if (!stick.online) throw new HttpError(409, "The stick is offline. Turn it on and try again.");
    return stick;
  };

  /** Send the name of a stick to the stick, if it has another name. */
  const sendName = (id: number) => {
    const name = sticks.nameToSend(id);
    if (name === null) return;
    tasks.run(id, { type: "settings", name }).catch((error) => {
      // Try again later, unless the stick refused the name.
      if (!(error instanceof HttpError && error.status === 502)) sticks.forgetSentName(id);
    });
  };

  // Dashboard

  await app.register(async (web) => {
    // Other websites can't send this header, so this prevents cross-site requests (CSRF).
    web.addHook("onRequest", async (request) => {
      if (request.method !== "GET" && request.headers["x-netstick"] !== "1") {
        throw new HttpError(403, "Missing X-NetStick header.");
      }
    });

    /** Check if a request uses the https address of the server itself, not the one of a reverse proxy. */
    const isOwnHttps = (request: FastifyRequest) => request.raw.socket instanceof TLSSocket;

    // The http and https address of the server share the cookie. With "secure", http can't use or replace it.
    const signIn = (request: FastifyRequest, reply: FastifyReply) => {
      const session = auth.newSession();
      reply.setCookie(SESSION_COOKIE, session.token, {
        path: "/",
        httpOnly: true,
        sameSite: "strict",
        secure: request.protocol === "https" && !isOwnHttps(request),
        maxAge: session.maxAgeSeconds,
      });
      return { ok: true };
    };

    web.get("/api/session", async (request) => {
      const signedIn = auth.sessionValid(request.cookies[SESSION_COOKIE]);
      return { setupNeeded: auth.setupNeeded(), signedIn, ...(signedIn && { version: VERSION }) };
    });

    web.post("/api/setup", async (request, reply) => {
      loginFailures.check(request.ip);
      try {
        await auth.setup(body(request).code, body(request).password);
        log.info("Account", `Password chosen from ${request.ip}`);
      } catch (error) {
        if (error instanceof HttpError && error.status === 403) {
          loginFailures.fail(request.ip);
          log.warning("Account", `Wrong setup code from ${request.ip}`);
        }
        throw error;
      }
      return signIn(request, reply);
    });

    web.post("/api/login", async (request, reply) => {
      loginFailures.check(request.ip);
      if (!(await auth.checkPassword(body(request).password))) {
        loginFailures.fail(request.ip);
        log.warning("Account", `Wrong password from ${request.ip}`);
        throw new HttpError(401, "Wrong password.");
      }
      log.info("Account", `Signed in from ${request.ip}`);
      loginFailures.succeed(request.ip);
      return signIn(request, reply);
    });

    await web.register(async (signedIn) => {
      signedIn.addHook("onRequest", async (request) => {
        if (!auth.sessionValid(request.cookies[SESSION_COOKIE])) throw new HttpError(401, "You are not signed in.");
      });

      signedIn.addHook("onResponse", async (request, reply) => {
        if (request.method !== "GET" && reply.statusCode < 400) tasks.changed();
      });

      signedIn.post("/api/logout", async (request, reply) => {
        auth.endSession(request.cookies[SESSION_COOKIE]);
        log.info("Account", `Signed out from ${request.ip}`);
        reply.clearCookie(SESSION_COOKIE, { path: "/" });
        return { ok: true };
      });

      signedIn.post("/api/password", async (request, reply) => {
        loginFailures.check(request.ip);
        if (!(await auth.checkPassword(body(request).current))) {
          loginFailures.fail(request.ip);
          log.warning("Account", `Wrong password from ${request.ip}`);
          throw new HttpError(403, "Your current password is wrong.");
        }
        await auth.changePassword(body(request).password);
        log.info("Account", `Password changed from ${request.ip}`);
        return signIn(request, reply);
      });

      const { move, ...dataFolder } = options.dataFolder ?? { path: config.dataDir, setIn: "variable", problem: null };
      signedIn.get("/api/settings", async () => ({ dataFolder, storage: library.storage() }));
      if (move) {
        signedIn.get<{ Querystring: { path?: string } }>("/api/server-folders", async (request) => listFolders(request.query.path));
        signedIn.post("/api/server-folders", async (request, reply) => reply.code(201).send(await makeFolder(body(request).path, body(request).name)));
        signedIn.post("/api/settings/data-folder", async (request, reply) => {
          await move(body(request).path);
          return reply.code(202).send({ ok: true });
        });
      }

      signedIn.get("/api/library", async (request) => ({
        folders: library.folders(),
        files: library.files(),
        maxUploadBytes: config.maxUploadBytes,
        storage: library.storage(),
        trashCount: library.trashCount(),
        // Behind a reverse proxy, sticks use the address of the proxy.
        ports: options.certificate && !request.headers["x-forwarded-for"] ? { http: config.publicPort, https: config.publicHttpsPort } : null,
        inDocker: options.dataFolder?.setIn === "docker",
      }));

      signedIn.post("/api/folders", async (request, reply) => {
        const { parentId = null, name } = body(request);
        return reply.code(201).send(library.createFolder(parentFrom(parentId), name));
      });
      signedIn.patch<{ Params: { id: string } }>("/api/folders/:id", async (request) => {
        const { name, parentId } = body(request);
        return library.updateFolder(idFrom(request.params.id), {
          name,
          parentId: parentId === undefined ? undefined : parentFrom(parentId),
        });
      });
      signedIn.delete<{ Params: { id: string } }>("/api/folders/:id", async (request) => ({
        trashId: library.deleteFolder(idFrom(request.params.id)),
      }));

      const uploadOptions = {
        bodyLimit: config.maxUploadBytes,
        onRequest: async (_request: FastifyRequest, reply: FastifyReply) => void reply.raw.once("close", tasks.startUpload()),
      };
      signedIn.post<{ Querystring: Record<string, string> }>(
        "/api/files",
        uploadOptions,
        async (request, reply) => {
          const [source, limits] = uploadFrom(request, config.maxUploadBytes);
          const { folder = "", name, replace } = request.query;
          const file = await library.addFile(source, { folderId: parentFrom(folder), name, replace: replace === "1", ...limits });
          return reply.code(201).send(file);
        },
      );
      signedIn.get<{ Params: { id: string } }>("/api/files/:id/content", async (request, reply) => {
        const file = library.file(idFrom(request.params.id));
        return sendFile(request, reply, { name: file.name, size: file.size, path: library.blobPath(file.sha256) });
      });
      signedIn.put<{ Params: { id: string }; Querystring: { old?: string } }>("/api/files/:id/content", uploadOptions, async (request) => {
        const [source, limits] = uploadFrom(request, config.maxUploadBytes);
        return library.changeContents(idFrom(request.params.id), source, request.query.old, limits);
      });
      signedIn.patch<{ Params: { id: string } }>("/api/files/:id", async (request) => {
        const { name, folderId } = body(request);
        return library.updateFile(idFrom(request.params.id), {
          name,
          folderId: folderId === undefined ? undefined : parentFrom(folderId),
        });
      });
      signedIn.delete<{ Params: { id: string } }>("/api/files/:id", async (request) => ({
        trashId: library.deleteFile(idFrom(request.params.id)),
      }));

      signedIn.get<{ Querystring: Record<string, string> }>("/api/logs", async ({ query }) => {
        const newestId = log.newestId();
        // The dashboard asks this every few seconds, so keep the answer short if nothing changed.
        if (query.seen && Number(query.seen) === newestId) return { newestId, lines: null, hasMore: false };
        return { newestId, ...log.list(logFilterFrom(query)) };
      });
      // Sends each new line as JSON. The fields are the same as in /api/logs.
      signedIn.get("/api/logs/live", { websocket: true, onRequest: checkOrigin }, (socket, request) => {
        const stop = log.listen((line) => {
          // Somebody can sign out while the socket is open.
          if (auth.sessionValid(request.cookies[SESSION_COOKIE])) socket.send(JSON.stringify(line));
          else socket.close();
        });
        // Some proxies close a connection that is quiet for a minute.
        const timer = setInterval(() => socket.ping(), 30_000);
        socket.on("error", () => socket.terminate());
        socket.on("close", () => {
          clearInterval(timer);
          stop();
        });
      });
      // The server can be in another time zone, and in Docker it usually is. So the browser sends its own.
      signedIn.get<{ Querystring: Record<string, string> }>("/api/logs/file", async ({ query }, reply) => {
        const zone = query.zone || undefined;
        let now: string;
        try {
          now = timeText(Date.now(), zone).slice(0, 16).replace(" ", "-").replace(":", ""); // like 2027-01-02-1428
        } catch {
          throw new HttpError(400, "Unknown time zone.");
        }
        return reply
          .type("text/plain; charset=utf-8")
          .header("Content-Disposition", `attachment; filename="netstick-log-server-${now}.txt"`)
          .send(log.text(zone));
      });

      signedIn.get("/api/trash", async () => library.trash());
      signedIn.delete("/api/trash", async (_request, reply) => {
        library.emptyTrash(Infinity);
        return reply.code(204).send();
      });
      signedIn.post<{ Params: { id: string } }>("/api/trash/:id/restore", async (request) =>
        library.restore(idFrom(request.params.id)),
      );

      signedIn.get("/api/firmware", async () => {
        const httpsPort = config.publicHttpsPort || null;
        // In Docker, the server only knows the address inside its own network.
        const host = httpsPort && options.dataFolder?.setIn !== "docker" ? await findLanAddress() : null;
        return { cable: firmware.forCable(), notes: firmware.notes(), httpsPort, httpsAddress: host && `https://${host}:${httpsPort}` };
      });
      signedIn.get("/api/wifi-networks", async (request) => {
        // Only the installers put the server on a computer of the user. Another computer can be on another network.
        const isHere = options.dataFolder?.setIn === "dashboard" && isThisComputer(request.ip);
        return { networks: isHere ? await savedWifiNetworks() : [] };
      });
      signedIn.get<{ Params: { board: string } }>("/api/firmware/:board", async (request, reply) =>
        reply.type("application/octet-stream").send(await firmware.cableFile(request.params.board)),
      );
      signedIn.get("/api/mock-stick", async (_request, reply) => {
        if (!existsSync(MOCK_STICK)) throw new HttpError(404, "The mock stick isn't built yet. Run npm run build.");
        return reply
          .type("text/javascript; charset=utf-8")
          .header("Content-Disposition", 'attachment; filename="mock-stick.mjs"')
          .send(readFileSync(MOCK_STICK));
      });
      signedIn.get("/api/sticks", async () => {
        // The dashboard asks this every few seconds, so new firmware shows up while someone is looking.
        void checkFirmware();
        return sticks.list();
      });
      signedIn.post("/api/sticks", async (request, reply) => reply.code(201).send(sticks.create(body(request).name)));
      signedIn.patch<{ Params: { id: string } }>("/api/sticks/:id", async (request) => {
        const stick = sticks.update(idFrom(request.params.id), body(request));
        sendName(stick.id);
        return stick;
      });
      signedIn.patch<{ Params: { id: string } }>("/api/sticks/:id/device", async (request) => {
        const { hostname, screen } = body(request);
        const change: StickSettings = {
          ...(hostname !== undefined && { hostname: hostnameFrom(hostname) }),
          ...(screen !== undefined && { screen: screenFrom(screen) }),
        };
        const stick = askable(idFrom(request.params.id));
        if (stick.progress) throw new HttpError(409, "The stick is syncing. Try again when it is done.");
        await tasks.run(stick.id, { type: "settings", ...change });
        const { device } = sticks.get(stick.id);
        // The stick sends its standard name by itself.
        if (device) sticks.setDevice(stick.id, { ...device, ...change, hostname: change.hostname || device.hostname });
        return sticks.get(stick.id);
      });
      signedIn.post<{ Params: { id: string } }>("/api/sticks/:id/open", async (request) => {
        const stick = sticks.get(idFrom(request.params.id));
        const isBusy = stick.progress !== null || stick.firmwareUpdate?.state === "copying";
        if (!stick.device || !stick.online || isBusy) return { code: null };
        const code = randomBytes(16).toString("hex");
        const isReady = await tasks.runWithin(OPEN_PAGE_MS, stick.id, { type: "open-page", code });
        return { code: isReady ? code : null };
      });
      signedIn.post<{ Params: { id: string } }>("/api/sticks/:id/firmware", async (request, reply) => {
        const { id, device, newFirmware } = askable(idFrom(request.params.id));
        if (!newFirmware) throw new HttpError(409, "This stick already has the newest firmware.");
        updates.start(id, firmware.build(device!.updateBoard));
        return reply.code(204).send();
      });
      signedIn.delete<{ Params: { id: string } }>("/api/sticks/:id/firmware", async (request, reply) => {
        updates.cancel(sticks.get(idFrom(request.params.id)).id);
        return reply.code(204).send();
      });
      signedIn.put<{ Params: { id: string } }>("/api/sticks/:id/contents", { bodyLimit: 1024 * 1024 }, async (request) =>
        sticks.choose(idFrom(request.params.id), "chosen", selectionFrom(body(request))),
      );
      signedIn.put<{ Params: { id: string } }>("/api/sticks/:id/left-out", { bodyLimit: 1024 * 1024 }, async (request) =>
        sticks.choose(idFrom(request.params.id), "leftOut", selectionFrom(body(request))),
      );
      signedIn.get<{ Params: { id: string } }>("/api/sticks/:id/own-files", async (request) =>
        sticks.ownFiles(idFrom(request.params.id)),
      );
      signedIn.post<{ Params: { id: string } }>("/api/sticks/:id/copies", async (request, reply) => {
        const stick = askable(idFrom(request.params.id));
        const file = sticks.ownFile(stick.id, body(request).path);
        if (file.size > config.maxUploadBytes) {
          throw new HttpError(413, `This file is too large for the server. The maximum is ${Math.floor(config.maxUploadBytes / 1048576)} MB.`);
        }
        const copy = copies.start(stick.id, file, async (progress) => {
          const upload = await tasks.run(stick.id, { type: "send-file", path: file.path }, (bytes) => (progress.bytesDone = bytes));
          if (!upload) throw new HttpError(502, "The stick didn't send the file.");
          return upload;
        });
        return reply.code(201).send(copy);
      });
      signedIn.get<{ Params: { id: string } }>("/api/copies/:id", async (request) => copies.describe(request.params.id));
      signedIn.get<{ Params: { id: string } }>("/api/copies/:id/content", async (request, reply) => {
        const { path, upload } = copies.open(request.params.id);
        return sendFile(request, reply, { name: path.split("/").at(-1)!, size: upload.size, path: upload.temp });
      });
      signedIn.post<{ Params: { id: string } }>("/api/copies/:id/library", async (request, reply) => {
        const { stickId, path, upload } = copies.open(request.params.id);
        const replace = body(request).replace === true;
        return reply.code(201).send(copies.use(upload, (copy) => sticks.addFromStick(stickId, copy, path, replace)));
      });
      signedIn.delete<{ Params: { id: string } }>("/api/copies/:id", async (request, reply) => {
        copies.close(request.params.id);
        return reply.code(204).send();
      });

      signedIn.post<{ Params: { id: string } }>("/api/sticks/:id/restore", async (request) =>
        sticks.restore(idFrom(request.params.id)),
      );
      signedIn.delete<{ Params: { id: string } }>("/api/sticks/:id", async (request, reply) => {
        const id = idFrom(request.params.id);
        sticks.remove(id);
        tasks.cancel(id, "The stick was removed.");
        return reply.code(204).send();
      });
      signedIn.post<{ Params: { id: string } }>("/api/sticks/:id/pair-code", async (request) =>
        sticks.newPairCode(idFrom(request.params.id)),
      );
      // What the dashboard puts on the stick together with the firmware, see docs/sync-protocol.md.
      signedIn.post<{ Params: { id: string } }>("/api/sticks/:id/flash", async (request) => {
        const server = cleanStickServer(body(request).server);
        const id = idFrom(request.params.id);
        // Another port is a reverse proxy, with another certificate.
        const isOurs = Number(server.port || 443) === config.publicHttpsPort;
        return {
          server: server.origin,
          certificate: (isOurs && options.certificate) || "",
          code: sticks.newFlashCode(id),
          name: sticks.get(id).name,
        };
      });
      signedIn.put<{ Params: { id: string } }>("/api/sticks/:id/root", async (request) =>
        sticks.assignRoot(idFrom(request.params.id), true),
      );
      signedIn.delete<{ Params: { id: string } }>("/api/sticks/:id/root", async (request) =>
        sticks.assignRoot(idFrom(request.params.id), false),
      );
      for (const kind of ["folder", "file"] as const) {
        const url = `/api/sticks/:id/${kind}s/:item`;
        type Params = { Params: { id: string; item: string } };
        signedIn.put<Params>(url, async ({ params }) => sticks.assign(idFrom(params.id), kind, idFrom(params.item), true));
        signedIn.delete<Params>(url, async ({ params }) => sticks.assign(idFrom(params.id), kind, idFrom(params.item), false));
      }
    });
  });

  // Sticks, see docs/sync-protocol.md

  // A stick asks this over https if it doesn't know the certificate. The pairing code proves if it is the right one.
  app.get("/api/device/certificate", async (request) => {
    // Behind a reverse proxy, the stick can't reach our own https port.
    if (!options.certificate || request.headers["x-forwarded-for"]) throw new HttpError(404, "This server has no certificate of its own.");
    return { certificate: options.certificate };
  });

  app.post("/api/device/pair", async (request) => {
    pairFailures.check(request.ip);
    const { nonce, proof, board, firmware } = body(request);
    if (typeof nonce !== "string" || !/^[0-9a-f]{32}$/.test(nonce)) throw new HttpError(400, "The stick didn't send a nonce.");
    // Without https there is no certificate. A reverse proxy has its own, which we don't know.
    const usesOurs = (request.raw.socket as TLSSocket).encrypted && !request.headers["x-forwarded-for"];
    const certificate = (usesOurs && options.certificate) || "";
    for (const waiting of sticks.waitingForPairing()) {
      const makeServerProof = await checkStick(waiting.codeHash, certificate, nonce, proof);
      const paired = makeServerProof && sticks.pair(waiting, { board: shortText(board, 60) ?? undefined, firmware: shortText(firmware, 60) ?? undefined });
      if (paired) return { ...paired, proof: makeServerProof(paired.token) };
    }
    pairFailures.fail(request.ip);
    log.warning("Sticks", `Wrong or expired pairing code from ${request.ip}`);
    throw new HttpError(403, "The pairing code is wrong or expired.");
  });

  await app.register(async (device) => {
    device.addContentTypeParser("application/x-ndjson", { parseAs: "string" }, (_request, text, done) => done(null, text));
    device.addHook("onRequest", async (request) => {
      const token = /^Bearer (\S+)$/.exec(request.headers.authorization ?? "")?.[1];
      const id = token ? sticks.authenticate(token) : null;
      if (id === null) throw new HttpError(401, "This stick isn't paired with this server.");
      request.stickId = id;
    });

    device.post("/api/device/disconnect", async (request, reply) => {
      sticks.disconnect(request.stickId);
      return reply.code(204).send();
    });

    device.get("/api/device/manifest", async (request, reply) => {
      const { revision, files } = sticks.giveManifest(request.stickId);
      const etag = `"${revision}-${config.pollSeconds}"`;
      reply.header("ETag", etag);
      if (request.headers["if-none-match"] === etag) return reply.code(304).send();
      // Send one JSON object per line, because a stick doesn't have the memory to parse a long list.
      const lines = [{ netstick: 1, revision, files: files.length, pollSeconds: config.pollSeconds }, ...files];
      return reply.type("application/x-ndjson").send(lines.map((line) => JSON.stringify(line) + "\n").join(""));
    });

    device.get<{ Params: { sha256: string } }>("/api/device/files/:sha256", async (request, reply) => {
      const file = sticks.manifest(request.stickId).files.find((entry) => entry.sha256 === request.params.sha256);
      if (!file) throw new HttpError(404, "This file isn't assigned to this stick.");
      const start = startSending(request, reply, file.size);
      const download = sticks.followDownload(request.stickId, file.path, start);
      reply.raw.once("finish", download.complete);
      const onSent = (bytes: number) => {
        download.sent(bytes);
        tasks.active(request.stickId);
      };
      return reply.send(countedStream(library.blobPath(file.sha256), start, onSent));
    });

    device.post("/api/device/progress", async (request, reply) => {
      const fields = body(request);
      const [files, bytes, totalBytes, freeBytes] = [fields.files, fields.bytes, fields.totalBytes, fields.freeBytes].map(byteCount);
      if (files == null || bytes == null || totalBytes == null || freeBytes == null) throw new HttpError(400, "The progress is not valid.");
      sticks.startProgress(request.stickId, files, bytes);
      if (files) log.stick(request.stickId, `Downloads ${files} ${files === 1 ? "file" : "files"}, ${formatBytes(bytes)}`);
      sticks.setStorage(request.stickId, totalBytes, freeBytes);
      return reply.code(204).send();
    });

    device.post("/api/device/own-files", { bodyLimit: 1024 * 1024 }, async (request, reply) => {
      const { files, more } = ownFilesFrom(request.body);
      sticks.reportOwnFiles(request.stickId, files, more);
      return reply.code(204).send();
    });

    device.get<{ Querystring: Record<string, string> }>("/api/device/tasks", async (request, reply) => {
      const id = request.stickId;
      tasks.active(id);
      sendName(id);
      const seconds = Math.min(Number(request.query.wait) || 0, MAX_WAIT_SECONDS);
      const needsSync = () => !sticks.exists(id) || sticks.hasOldManifest(id);
      const closed = new AbortController();
      reply.raw.once("close", () => closed.abort());
      const todo = await tasks.next(id, seconds * 1000, needsSync, () => updates.tasks(id), closed.signal);
      if (!sticks.exists(id)) throw new HttpError(401, "This stick isn't paired with this server.");
      return todo.length ? { tasks: todo } : reply.code(204).send();
    });

    device.post<{ Params: { id: string } }>("/api/device/tasks/:id", { bodyLimit: config.maxUploadBytes }, async (request, reply) => {
      const error = shortText(body(request).error);
      if (updates.hasTask(request.stickId, request.params.id)) {
        updates.answer(request.stickId, request.params.id, error);
        return reply.code(204).send();
      }
      const { task, onProgress } = tasks.find(request.stickId, request.params.id);
      const isFile = request.headers["content-type"] === "application/octet-stream";
      if (error || !isFile) {
        tasks.finish(request.stickId, task.id, error ? new HttpError(502, error) : null);
        return reply.code(204).send();
      }
      let bytesDone = 0;
      const [source, limits] = uploadFrom(request, config.maxUploadBytes);
      const upload = await library.receive(source, limits, (bytes) => {
        tasks.active(request.stickId);
        onProgress((bytesDone += bytes));
      });
      try {
        tasks.finish(request.stickId, task.id, upload);
      } catch (problem) {
        rmSync(upload.temp, { force: true });
        throw problem;
      }
      return reply.code(204).send();
    });

    device.post<{ Params: { id: string } }>("/api/device/tasks/:id/progress", async (request, reply) => {
      updates.setProgress(request.stickId, request.params.id, byteCount(body(request).bytesDone));
      tasks.active(request.stickId);
      return reply.code(204).send();
    });

    device.post<{ Params: { id: string } }>("/api/device/tasks/:id/start", async (request, reply) => {
      updates.restart(request.stickId, request.params.id);
      return reply.code(204).send();
    });

    device.post<{ Querystring: Record<string, string> }>("/api/device/files", { bodyLimit: config.maxUploadBytes }, async (request, reply) => {
      const { path, replace } = request.query;
      checkStickPath(path);
      const upload = await library.receive(...uploadFrom(request, config.maxUploadBytes));
      try {
        sticks.addFromStick(request.stickId, upload, path, replace === "1");
      } finally {
        rmSync(upload.temp, { force: true });
      }
      tasks.changed();
      return reply.code(204).send();
    });

    device.post("/api/device/settings", async (request, reply) => {
      const { name, ip, port, hostname, screen, firmware: own } = body(request);
      const fields = Object(own) as Fields;
      const board = shortText(fields.board, 60);
      const version = shortText(fields.version, 60);
      if (!board || !version) throw new HttpError(400, "The firmware is not valid.");
      if (typeof ip !== "string" || !isIP(ip)) throw new HttpError(400, "The IP address is not valid.");
      sticks.setDevice(request.stickId, {
        name: shortText(name, 200) ?? "",
        ip,
        ...(port !== undefined && { port: portFrom(port) }),
        hostname: hostnameFrom(hostname),
        screen: screen ? screenFrom(screen) : null,
        updateBoard: board,
      });
      sticks.setFirmware(request.stickId, version);
      sendName(request.stickId);
      return reply.code(204).send();
    });

    device.post("/api/device/status", async (request, reply) => {
      const status = body(request);
      sticks.report(request.stickId, {
        revision: shortText(status.revision, 64),
        totalBytes: byteCount(status.totalBytes),
        freeBytes: byteCount(status.freeBytes),
        error: shortText(status.error),
        firmware: shortText(status.firmware, 60),
      });
      return reply.code(204).send();
    });
  });

  return app;
}
