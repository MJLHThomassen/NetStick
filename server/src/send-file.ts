import { createReadStream } from "node:fs";
import type { FastifyReply, FastifyRequest } from "fastify";
import { HttpError } from "./errors.ts";
import { mediaOf } from "./media-types.ts";

/**
 * Read which bytes the browser asks for, for example "bytes=0-499" or "bytes=-500".
 * @returns The first and last byte, or null to send the whole file
 */
function rangeOf(header: string | undefined, size: number): { start: number; end: number } | null {
  const match = /^bytes=(\d*)-(\d*)$/.exec(header ?? "");
  if (!match || (!match[1] && !match[2])) return null;
  const last = size - 1;
  if (!match[1]) return { start: Math.max(0, size - Number(match[2])), end: last };
  return { start: Number(match[1]), end: match[2] ? Math.min(Number(match[2]), last) : last };
}

/** Send a file to the browser. With "?view" in the URL the browser can show it, otherwise it is a download. */
export function sendFile(request: FastifyRequest, reply: FastifyReply, file: { name: string; size: number; path: string }): FastifyReply {
  const media = Object.hasOwn(request.query as object, "view") ? mediaOf(file.name) : null;
  reply.header("Content-Disposition", `${media ? "inline" : "attachment"}; filename*=UTF-8''${encodeURIComponent(file.name)}`);
  reply.header("Cache-Control", "private, no-cache");
  reply.header("Accept-Ranges", "bytes");
  // Lets our own page show a PDF or web page in a frame. The file itself can't load anything or run scripts.
  if (media) {
    // Without the sandbox, a web page has the same rights as the dashboard. A PDF doesn't open with it.
    const sandbox = media.kind === "page" ? "sandbox; " : "";
    reply.header("Content-Security-Policy", `${sandbox}default-src 'none'; img-src data:; style-src 'unsafe-inline'; frame-ancestors 'self'`);
  }

  const range = rangeOf(request.headers.range, file.size);
  if (range && (range.start > range.end || range.start >= file.size)) {
    reply.header("Content-Range", `bytes */${file.size}`);
    throw new HttpError(416, "The range is past the end of the file.");
  }
  const { start, end } = range ?? { start: 0, end: file.size - 1 };
  if (range) reply.code(206).header("Content-Range", `bytes ${start}-${end}/${file.size}`);
  return reply
    .header("Content-Length", end - start + 1)
    .type(media?.type ?? "application/octet-stream")
    .send(createReadStream(file.path, file.size ? { start, end } : {}));
}
