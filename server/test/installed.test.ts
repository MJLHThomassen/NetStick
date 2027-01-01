import assert from "node:assert/strict";
import { type ChildProcess, spawn } from "node:child_process";
import { once } from "node:events";
import { existsSync, mkdtempSync, readFileSync, rmSync } from "node:fs";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { after, test } from "node:test";
import { fileURLToPath } from "node:url";

const fileUrl = (path: string) => fileURLToPath(new URL(path, import.meta.url));
const folder = mkdtempSync(join(tmpdir(), "netstick-"));
const addressFile = join(folder, "address.txt");
let server: ChildProcess | undefined;
/** Another program that uses the first port. */
const other = createServer();

/** Start the server like the installers do, and wait until it is ready. */
async function start(): Promise<string> {
  server = spawn(process.execPath, [fileUrl("../src/installed.ts"), folder], { env: { ...process.env, NETSTICK_FIRMWARE_URL: "" }, stdio: "ignore" });
  while (!existsSync(addressFile) || !readFileSync(addressFile, "utf8").endsWith("\n")) {
    assert.equal(server.exitCode, null, "the server runs");
    await new Promise((resolve) => setTimeout(resolve, 20));
  }
  return readFileSync(addressFile, "utf8").trim();
}

async function stop(): Promise<void> {
  const exit = once(server!, "exit");
  server!.kill();
  await exit;
  rmSync(addressFile, { force: true });
}

/** Send a password to the server. */
const send = (address: string, path: string, body: object) =>
  fetch(new URL(path, address), {
    method: "POST",
    headers: { "x-netstick": "1", "content-type": "application/json" },
    body: JSON.stringify({ password: "correct horse battery", ...body }),
  });

after(() => {
  other.close();
  server?.kill();
  rmSync(folder, { recursive: true, force: true });
});

test("an installed server picks free ports and keeps them", async () => {
  other.listen(7842, "127.0.0.1");
  // If this computer already uses the port for something else, that's fine too.
  await Promise.race([once(other, "listening"), once(other, "error")]);

  const first = await start();
  assert.match(first, /^http:\/\/localhost:\d+\/#setup=[A-Z0-9]{4}-[A-Z0-9]{4}$/);
  const { port, hash } = new URL(first);
  assert.notEqual(port, "7842");
  assert.ok((await send(first, "/api/setup", { code: hash.slice("#setup=".length) })).ok);
  await stop();

  assert.equal(await start(), `http://localhost:${port}/`, "the same port, and no setup code anymore");
  assert.ok((await send(first, "/api/login", {})).ok, "the password is still there");
  await stop();
});
