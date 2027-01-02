// The https address of the server, with a certificate that the server makes itself.
// Sticks get this certificate when they pair. Browsers only allow USB on a secure page.
import { existsSync, mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { type Server, createServer } from "node:https";
import { join } from "node:path";
import type { FastifyInstance } from "fastify";
import { generate } from "selfsigned";

export interface Certificate {
  /** The private key. It must never leave the server. */
  key: string;
  cert: string;
}

const DAY_MS = 24 * 60 * 60 * 1000;

/** Get the certificate of the server. Makes one if there is none. Sticks only trust this one, so it never changes. */
export async function getCertificate(dataDir: string): Promise<Certificate> {
  // The key and the certificate are in one file, so they always belong together.
  const path = join(dataDir, "https.pem");
  if (existsSync(path)) {
    const pem = readFileSync(path, "utf8");
    return { key: pem, cert: pem.slice(pem.indexOf("-----BEGIN CERTIFICATE-----")) };
  }
  const made = await generate([{ name: "commonName", value: "NetStick" }], {
    keyType: "ec",
    algorithm: "sha256",
    notAfterDate: new Date(Date.now() + 100 * 365 * DAY_MS),
  });
  const pem = `${made.private.trim()}\n${made.cert.trim()}\n`;
  mkdirSync(dataDir, { recursive: true }); // there is nothing yet the first time
  writeFileSync(path, pem, { mode: 0o600 });
  return { key: pem, cert: `${made.cert.trim()}\n` };
}

/** Make the app available over https too. */
export async function startHttps(app: FastifyInstance, certificate: Certificate, port: number, host: string): Promise<Server> {
  const server = createServer(certificate, (request, response) => app.routing(request, response));
  server.on("upgrade", (request, socket, head) => app.server.emit("upgrade", request, socket, head)); // websockets
  await new Promise<void>((resolve, reject) => {
    server.once("error", reject);
    server.listen(port, host, resolve);
  });
  return server;
}
