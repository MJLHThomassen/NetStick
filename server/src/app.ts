import { createReadStream, existsSync, readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { Readable, Transform } from "node:stream";
import cookie from "@fastify/cookie";
import fastifyStatic from "@fastify/static";
import Fastify, { type FastifyInstance, type FastifyReply, type FastifyRequest } from "fastify";
import { Auth, FailureLimiter } from "./auth.ts";
import type { Config } from "./config.ts";
import { openDatabase } from "./db.ts";
import { HttpError } from "./errors.ts";
import { Library } from "./library.ts";
import { Sticks } from "./sticks.ts";
import type { OwnFile, Selection } from "./types.ts";

const DAY_MS = 24 * 60 * 60 * 1000;
const SESSION_COOKIE = "netstick_session";
const VERSION: string = JSON.parse(readFileSync(new URL("../package.json", import.meta.url), "utf8")).version;
/** The built dashboard. */
const DASHBOARD_DIR = fileURLToPath(new URL("../dist", import.meta.url));

declare module "fastify" {
  interface FastifyRequest {
    stickId: number;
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

export async function buildApp(
  config: Config,
  options: { logger?: boolean; announceSetupCode: (code: string) => void },
): Promise<FastifyInstance> {
  const db = openDatabase(config.dataDir);
  const auth = new Auth(db, options.announceSetupCode);
  const library = new Library(db, config.dataDir);
  const sticks = new Sticks(db, library, config.pollSeconds);
  const loginFailures = new FailureLimiter();
  const pairFailures = new FailureLimiter();

  const app = Fastify({
    logger: options.logger ? { level: "warn" } : false,
    trustProxy: (_address, hop) => hop < config.trustProxyHops,
    bodyLimit: 64 * 1024,
  });
  const cleanTrash = () => {
    library.emptyTrash(Date.now() - 30 * DAY_MS);
    sticks.emptyTrash(Date.now() - DAY_MS);
  };
  cleanTrash();
  const trashTimer = setInterval(cleanTrash, 60 * 60 * 1000).unref();
  app.addHook("onClose", () => {
    clearInterval(trashTimer);
    db.close();
  });
  await app.register(cookie);
  app.decorateRequest("stickId", 0);

  // Stream uploads to disk, they can be too large for memory.
  app.addContentTypeParser("application/octet-stream", (_request, payload, done) => done(null, payload));

  app.addHook("onSend", async (_request, reply) => {
    reply.header("X-Content-Type-Options", "nosniff");
    reply.header("Referrer-Policy", "no-referrer");
    reply.header(
      "Content-Security-Policy",
      "default-src 'self'; img-src 'self' blob: data:; object-src 'none'; base-uri 'none'; form-action 'self'; frame-ancestors 'none'",
    );
  });

  app.setErrorHandler((error: Error & { statusCode?: number }, request, reply) => {
    if (error instanceof HttpError) return reply.code(error.status).send({ error: error.message });
    if (error.statusCode && error.statusCode < 500) return reply.code(error.statusCode).send({ error: error.message });
    if (request.raw.destroyed) return reply.code(400).send({ error: "The connection was lost." });
    request.log.error(error);
    return reply.code(500).send({ error: "Something went wrong. Check the server logs for details." });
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

  // Dashboard

  const sendFile = (reply: FastifyReply, sha256: string, size: number) =>
    reply
      .header("Content-Length", size)
      .type("application/octet-stream")
      .send(createReadStream(library.blobPath(sha256)));

  await app.register(async (web) => {
    // Other websites can't send this header, so this prevents cross-site requests (CSRF).
    web.addHook("onRequest", async (request) => {
      if (request.method !== "GET" && request.headers["x-netstick"] !== "1") {
        throw new HttpError(403, "Missing X-NetStick header.");
      }
    });

    const signIn = (request: FastifyRequest, reply: FastifyReply) => {
      const session = auth.newSession();
      reply.setCookie(SESSION_COOKIE, session.token, {
        path: "/",
        httpOnly: true,
        sameSite: "strict",
        secure: request.protocol === "https",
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
      } catch (error) {
        if (error instanceof HttpError && error.status === 403) loginFailures.fail(request.ip);
        throw error;
      }
      return signIn(request, reply);
    });

    web.post("/api/login", async (request, reply) => {
      loginFailures.check(request.ip);
      if (!(await auth.checkPassword(body(request).password))) {
        loginFailures.fail(request.ip);
        throw new HttpError(401, "Wrong password.");
      }
      loginFailures.succeed(request.ip);
      return signIn(request, reply);
    });

    await web.register(async (signedIn) => {
      signedIn.addHook("onRequest", async (request) => {
        if (!auth.sessionValid(request.cookies[SESSION_COOKIE])) throw new HttpError(401, "You are not signed in.");
      });

      signedIn.post("/api/logout", async (request, reply) => {
        auth.endSession(request.cookies[SESSION_COOKIE]);
        reply.clearCookie(SESSION_COOKIE, { path: "/" });
        return { ok: true };
      });

      signedIn.post("/api/password", async (request, reply) => {
        loginFailures.check(request.ip);
        if (!(await auth.checkPassword(body(request).current))) {
          loginFailures.fail(request.ip);
          throw new HttpError(403, "Your current password is wrong.");
        }
        await auth.changePassword(body(request).password);
        return signIn(request, reply);
      });

      signedIn.get("/api/library", async () => ({
        folders: library.folders(),
        files: library.files(),
        maxUploadBytes: config.maxUploadBytes,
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

      signedIn.post<{ Querystring: Record<string, string> }>(
        "/api/files",
        { bodyLimit: config.maxUploadBytes },
        async (request, reply) => {
          if (request.headers["content-type"] !== "application/octet-stream") {
            throw new HttpError(415, "The content type must be application/octet-stream.");
          }
          const { folder = "", name, replace } = request.query;
          const length = request.headers["content-length"];
          const file = await library.addFile((request.body as Readable | undefined) ?? Readable.from([]), {
            folderId: parentFrom(folder),
            name,
            replace: replace === "1",
            maxBytes: config.maxUploadBytes,
            expectedBytes: length === undefined ? undefined : Number(length),
          });
          return reply.code(201).send(file);
        },
      );
      signedIn.get<{ Params: { id: string } }>("/api/files/:id/content", async (request, reply) => {
        const file = library.file(idFrom(request.params.id));
        reply.header("Content-Disposition", `attachment; filename*=UTF-8''${encodeURIComponent(file.name)}`);
        reply.header("Cache-Control", "private, no-cache");
        return sendFile(reply, file.sha256, file.size);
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

      signedIn.get("/api/trash", async () => library.trash());
      signedIn.delete("/api/trash", async (_request, reply) => {
        library.emptyTrash(Infinity);
        return reply.code(204).send();
      });
      signedIn.post<{ Params: { id: string } }>("/api/trash/:id/restore", async (request) =>
        library.restore(idFrom(request.params.id)),
      );

      signedIn.get("/api/sticks", async () => sticks.list());
      signedIn.post("/api/sticks", async (request, reply) => reply.code(201).send(sticks.create(body(request).name)));
      signedIn.patch<{ Params: { id: string } }>("/api/sticks/:id", async (request) =>
        sticks.update(idFrom(request.params.id), body(request)),
      );
      signedIn.put<{ Params: { id: string } }>("/api/sticks/:id/contents", { bodyLimit: 1024 * 1024 }, async (request) =>
        sticks.choose(idFrom(request.params.id), "chosen", selectionFrom(body(request))),
      );
      signedIn.put<{ Params: { id: string } }>("/api/sticks/:id/left-out", { bodyLimit: 1024 * 1024 }, async (request) =>
        sticks.choose(idFrom(request.params.id), "leftOut", selectionFrom(body(request))),
      );
      signedIn.get<{ Params: { id: string } }>("/api/sticks/:id/own-files", async (request) =>
        sticks.ownFiles(idFrom(request.params.id)),
      );
      signedIn.post<{ Params: { id: string } }>("/api/sticks/:id/restore", async (request) =>
        sticks.restore(idFrom(request.params.id)),
      );
      signedIn.delete<{ Params: { id: string } }>("/api/sticks/:id", async (request, reply) => {
        sticks.remove(idFrom(request.params.id));
        return reply.code(204).send();
      });
      signedIn.post<{ Params: { id: string } }>("/api/sticks/:id/pair-code", async (request) =>
        sticks.newPairCode(idFrom(request.params.id)),
      );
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

  app.post("/api/device/pair", async (request) => {
    pairFailures.check(request.ip);
    const { code, board, firmware } = body(request);
    const paired = sticks.pair(code, {
      board: shortText(board, 60) ?? undefined,
      firmware: shortText(firmware, 60) ?? undefined,
    });
    if (!paired) {
      pairFailures.fail(request.ip);
      throw new HttpError(403, "The pairing code is wrong or expired.");
    }
    return paired;
  });

  await app.register(async (device) => {
    device.addContentTypeParser("application/x-ndjson", { parseAs: "string" }, (_request, text, done) => done(null, text));
    device.addHook("onRequest", async (request) => {
      const token = /^Bearer (\S+)$/.exec(request.headers.authorization ?? "")?.[1];
      const id = token ? sticks.authenticate(token) : null;
      if (id === null) throw new HttpError(401, "This stick isn't paired with this server.");
      request.stickId = id;
    });

    device.get("/api/device/manifest", async (request, reply) => {
      const { revision, files } = sticks.manifest(request.stickId);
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
      reply.header("Accept-Ranges", "bytes");
      const from = /^bytes=(\d+)-$/.exec(request.headers.range ?? "")?.[1];
      const start = Number(from ?? 0);
      if (from !== undefined && start >= file.size) {
        reply.header("Content-Range", `bytes */${file.size}`);
        throw new HttpError(416, "The range is past the end of the file.");
      }
      const download = sticks.followDownload(request.stickId, file.path, start);
      const counter = new Transform({
        transform(part: Buffer, _encoding, done) {
          download.sent(part.length);
          done(null, part);
        },
      });
      reply.raw.once("finish", download.complete);
      if (from !== undefined) reply.code(206).header("Content-Range", `bytes ${start}-${file.size - 1}/${file.size}`);
      const content = createReadStream(library.blobPath(file.sha256), { start });
      content.on("error", (error) => counter.destroy(error));
      return reply
        .header("Content-Length", file.size - start)
        .type("application/octet-stream")
        .send(content.pipe(counter));
    });

    device.post("/api/device/progress", async (request, reply) => {
      const { files, bytes, totalBytes, freeBytes } = body(request);
      sticks.startProgress(request.stickId, byteCount(files), byteCount(bytes));
      sticks.setStorage(request.stickId, byteCount(totalBytes), byteCount(freeBytes));
      return reply.code(204).send();
    });

    device.post("/api/device/own-files", { bodyLimit: 1024 * 1024 }, async (request, reply) => {
      const { files, more } = ownFilesFrom(request.body);
      sticks.reportOwnFiles(request.stickId, files, more);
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
