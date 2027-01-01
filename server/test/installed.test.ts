import assert from "node:assert/strict";
import { type ChildProcess, execFileSync, spawn } from "node:child_process";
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

after(() => {
  server?.kill();
  rmSync(folder, { recursive: true, force: true });
});

test("an installed server picks free ports and keeps them", async () => {
  const other = createServer().listen(7842, "127.0.0.1");
  // Another program on this computer can use the port too, and that's fine.
  await Promise.race([once(other, "listening"), once(other, "error")]);

  const first = await start();
  assert.match(first, /^http:\/\/localhost:\d+\/#setup=[A-Z0-9]{4}-[A-Z0-9]{4}$/);
  const { port } = new URL(first);
  assert.notEqual(port, "7842");
  assert.match(execFileSync(process.execPath, [fileUrl("../installer/check.ts"), addressFile, "new"], { encoding: "utf8" }), /NetStick works/);
  await stop();
  other.close();

  assert.equal(await start(), `http://localhost:${port}/`, "the same port, and no setup code anymore");
  assert.match(execFileSync(process.execPath, [fileUrl("../installer/check.ts"), addressFile, "used"], { encoding: "utf8" }), /NetStick works/);
  await stop();
});
