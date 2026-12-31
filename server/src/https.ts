// The https address of the server. Browsers only allow USB on a secure page.
import { X509Certificate } from "node:crypto";
import { existsSync, readFileSync, writeFileSync } from "node:fs";
import { type Server, createServer } from "node:https";
import { join } from "node:path";
import type { FastifyInstance } from "fastify";
import { generate } from "selfsigned";

const DAY_MS = 24 * 60 * 60 * 1000;

/** Get the certificate of the server. Makes a new one if there is none, or if it ends within a year. */
export async function getCertificate(dataDir: string): Promise<{ key: string; cert: string }> {
  // The key and the certificate are in one file, so they always belong together.
  const path = join(dataDir, "https.pem");
  if (existsSync(path)) {
    const pem = readFileSync(path, "utf8");
    const end = Date.parse(new X509Certificate(pem).validTo);
    if (end - Date.now() > 365 * DAY_MS) return { key: pem, cert: pem };
  }
  const made = await generate([{ name: "commonName", value: "NetStick" }], {
    keyType: "ec",
    algorithm: "sha256",
    notAfterDate: new Date(Date.now() + 10 * 365 * DAY_MS),
  });
  const pem = `${made.private.trim()}\n${made.cert.trim()}\n`;
  writeFileSync(path, pem, { mode: 0o600 });
  return { key: pem, cert: pem };
}

/** Make the app available over https too. */
export async function startHttps(app: FastifyInstance, dataDir: string, port: number, host: string): Promise<Server> {
  const server = createServer(await getCertificate(dataDir), (request, response) => app.routing(request, response));
  await new Promise<void>((resolve, reject) => {
    server.once("error", reject);
    server.listen(port, host, resolve);
  });
  return server;
}
