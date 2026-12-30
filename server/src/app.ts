import { createReadStream } from "node:fs";
import { fileURLToPath } from "node:url";
import { Readable } from "node:stream";
import cookie from "@fastify/cookie";
import fastifyStatic from "@fastify/static";
import Fastify, { type FastifyInstance, type FastifyReply, type FastifyRequest } from "fastify";
import { Auth, FailureLimiter } from "./auth.ts";
import type { Config } from "./config.ts";
import { openDatabase } from "./db.ts";
import { HttpError } from "./errors.ts";
import { Library } from "./library.ts";
import { Sticks } from "./sticks.ts";

const SESSION_COOKIE = "netstick_session";
const PUBLIC_DIR = fileURLToPath(new URL("../public", import.meta.url));

declare module "fastify" {
  interface FastifyRequest {
    stickId: number;
  }
}

type Fields = Record<string, unknown>;

function idFrom(value: unknown): number {
  const id = typeof value === "string" ? Number(value) : value;
  if (typeof id !== "number" || !Number.isSafeInteger(id) || id < 1) throw new HttpError(400, "That id isn't valid.");
  return id;
}

/** null, "" and "null" stand for the top of the library. */
const parentFrom = (value: unknown): number | null =>
  value === null || value === "" || value === "null" ? null : idFrom(value);

const body = (request: FastifyRequest): Fields =>
  typeof request.body === "object" && request.body !== null ? (request.body as Fields) : {};

const shortText = (value: unknown, max = 200): string | null =>
  typeof value === "string" && value.trim() ? value.trim().slice(0, max) : null;

const byteCount = (value: unknown): number | null =>
  typeof value === "number" && Number.isSafeInteger(value) && value >= 0 ? value : null;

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
  app.addHook("onClose", () => db.close());
  await app.register(cookie);
  app.decorateRequest("stickId", 0);

  // Uploads are streamed to disk, never held in memory.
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
    if (request.raw.destroyed) return reply.code(400).send({ error: "The connection was cut off." });
    request.log.error(error);
    return reply.code(500).send({ error: "Something went wrong on the server. Its log has the details." });
  });
  app.setNotFoundHandler((_request, reply) => reply.code(404).send({ error: "Not found." }));

  await app.register(fastifyStatic, { root: PUBLIC_DIR, cacheControl: false });
  app.get("/api/health", async () => ({ ok: true }));

  // ---------------------------------------------------------------- Dashboard

  const sendFile = (reply: FastifyReply, sha256: string, size: number) =>
    reply
      .header("Content-Length", size)
      .type("application/octet-stream")
      .send(createReadStream(library.blobPath(sha256)));

  await app.register(async (web) => {
    // A form or script on another website can't add this header, so it can't act for a signed-in person.
    web.addHook("onRequest", async (request) => {
      if (request.method !== "GET" && request.headers["x-netstick"] !== "1") {
        throw new HttpError(403, "This request didn't come from the dashboard.");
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

    web.get("/api/session", async (request) => ({
      setupNeeded: auth.setupNeeded(),
      signedIn: auth.sessionValid(request.cookies[SESSION_COOKIE]),
    }));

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
        throw new HttpError(401, "That password isn't right.");
      }
      loginFailures.succeed(request.ip);
      return signIn(request, reply);
    });

    await web.register(async (signedIn) => {
      signedIn.addHook("onRequest", async (request) => {
        if (!auth.sessionValid(request.cookies[SESSION_COOKIE])) throw new HttpError(401, "Sign in first.");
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
          throw new HttpError(403, "Your current password isn't right.");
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
      signedIn.delete<{ Params: { id: string } }>("/api/folders/:id", async (request, reply) => {
        library.deleteFolder(idFrom(request.params.id));
        return reply.code(204).send();
      });

      signedIn.post<{ Querystring: Record<string, string> }>(
        "/api/files",
        { bodyLimit: config.maxUploadBytes },
        async (request, reply) => {
          if (request.headers["content-type"] !== "application/octet-stream") {
            throw new HttpError(415, "Send the file as application/octet-stream.");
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
      signedIn.delete<{ Params: { id: string } }>("/api/files/:id", async (request, reply) => {
        library.deleteFile(idFrom(request.params.id));
        return reply.code(204).send();
      });

      signedIn.get("/api/sticks", async () => sticks.list());
      signedIn.post("/api/sticks", async (request, reply) => reply.code(201).send(sticks.create(body(request).name)));
      signedIn.patch<{ Params: { id: string } }>("/api/sticks/:id", async (request) =>
        sticks.update(idFrom(request.params.id), { name: body(request).name, basePath: body(request).basePath }),
      );
      signedIn.delete<{ Params: { id: string } }>("/api/sticks/:id", async (request, reply) => {
        sticks.remove(idFrom(request.params.id));
        return reply.code(204).send();
      });
      signedIn.post<{ Params: { id: string } }>("/api/sticks/:id/pair-code", async (request) =>
        sticks.newPairCode(idFrom(request.params.id)),
      );
      for (const kind of ["folder", "file"] as const) {
        const url = `/api/sticks/:id/${kind}s/:item`;
        type Params = { Params: { id: string; item: string } };
        signedIn.put<Params>(url, async ({ params }) => sticks.assign(idFrom(params.id), kind, idFrom(params.item), true));
        signedIn.delete<Params>(url, async ({ params }) => sticks.assign(idFrom(params.id), kind, idFrom(params.item), false));
      }
    });
  });

  // ------------------------------------------------- Sticks (see docs/sync-protocol.md)

  app.post("/api/device/pair", async (request) => {
    pairFailures.check(request.ip);
    const { code, board, firmware } = body(request);
    const paired = sticks.pair(code, {
      board: shortText(board, 60) ?? undefined,
      firmware: shortText(firmware, 60) ?? undefined,
    });
    if (!paired) {
      pairFailures.fail(request.ip);
      throw new HttpError(403, "That pairing code is wrong or has expired.");
    }
    return paired;
  });

  await app.register(async (device) => {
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
      // One JSON object per line, so a stick can work through thousands of files one line at a time.
      const lines = [{ netstick: 1, revision, files: files.length, pollSeconds: config.pollSeconds }, ...files];
      return reply.type("application/x-ndjson").send(lines.map((line) => JSON.stringify(line) + "\n").join(""));
    });

    device.get<{ Params: { sha256: string } }>("/api/device/files/:sha256", async (request, reply) => {
      const file = sticks.manifest(request.stickId).files.find((entry) => entry.sha256 === request.params.sha256);
      if (!file) throw new HttpError(404, "This file isn't assigned to this stick.");
      reply.header("Accept-Ranges", "bytes");
      const from = /^bytes=(\d+)-$/.exec(request.headers.range ?? "")?.[1];
      if (from === undefined) return sendFile(reply, file.sha256, file.size);
      const start = Number(from);
      if (start >= file.size) {
        reply.header("Content-Range", `bytes */${file.size}`);
        throw new HttpError(416, "That range is past the end of the file.");
      }
      return reply
        .code(206)
        .header("Content-Range", `bytes ${start}-${file.size - 1}/${file.size}`)
        .header("Content-Length", file.size - start)
        .type("application/octet-stream")
        .send(createReadStream(library.blobPath(file.sha256), { start }));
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
