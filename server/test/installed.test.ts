import assert from "node:assert/strict";
import { type ChildProcess, spawn } from "node:child_process";
import { once } from "node:events";
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from "node:fs";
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

/** Send a request as somebody who is signed in. */
async function call(address: string, cookie: string, method: string, path: string, body?: Buffer | object): Promise<{ status: number; json: any }> {
  const raw = Buffer.isBuffer(body);
  const response = await fetch(new URL(path, address), {
    method,
    headers: { "x-netstick": "1", cookie, ...(body && { "content-type": raw ? "application/octet-stream" : "application/json" }) },
    ...(body && { body: raw ? new Uint8Array(body) : JSON.stringify(body) }),
  });
  return { status: response.status, json: await response.json().catch(() => null) };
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
  await once(other, "listening").catch(() => null);

  const first = await start();
  assert.match(first, /^http:\/\/localhost:\d+\/#setup=[A-Z0-9]{4}-[A-Z0-9]{4}$/);
  const { port, hash } = new URL(first);
  assert.notEqual(port, "7842");
  assert.ok((await send(first, "/api/setup", { code: hash.slice("#setup=".length) })).ok);
  assert.equal(readFileSync(addressFile, "utf8").trim(), `http://localhost:${port}/`, "no setup code anymore");
  await stop();

  assert.equal(await start(), `http://localhost:${port}/`, "the same port");
  assert.ok((await send(first, "/api/login", {})).ok, "the password is still there");
  await stop();
});

test("move the files of an installed server to another folder", async () => {
  const address = await start();
  const cookie = (await send(address, "/api/login", {})).headers.getSetCookie()[0]!.split(";")[0]!;
  const get = async (path: string) => (await call(address, cookie, "GET", path)).json;
  const move = (path: unknown) => call(address, cookie, "POST", "/api/settings/data-folder", { path });
  const contents = Buffer.from("a design");
  const upload = await call(address, cookie, "POST", "/api/files?name=Rose.pes", contents);
  assert.equal(upload.status, 201, JSON.stringify(upload.json));

  const old = join(folder, "data");
  writeFileSync(join(old, "my own notes.txt"), "keep this");
  const disk = join(folder, "disk");
  mkdirSync(disk);
  assert.equal((await get("/api/settings")).dataFolder.path, old);
  const { json: made } = await call(address, cookie, "POST", "/api/server-folders", { path: disk, name: "Designs" });
  const choices = await get(`/api/server-folders?path=${encodeURIComponent(disk)}`);
  assert.deepEqual(choices.folders, [{ name: "Designs", path: made.path }]);

  assert.equal((await move("not/a/path")).status, 400);
  assert.equal((await move("//server/share")).status, 400, "a network folder");
  assert.equal((await move(join(folder, "nothing"))).status, 404);
  assert.equal((await move(old)).status, 400, "a folder in the folder itself");
  assert.equal((await move(made.path)).status, 202);
  const target = join(made.path, "NetStick");
  while ((await get("/api/settings").catch(() => null))?.dataFolder?.path !== target) await new Promise((resolve) => setTimeout(resolve, 20));

  const [file] = (await get("/api/library")).files;
  const download = await fetch(new URL(`/api/files/${file.id}/content`, address), { headers: { cookie } });
  assert.equal(await download.text(), contents.toString());
  while (readdirSync(old).length > 1) await new Promise((resolve) => setTimeout(resolve, 20));
  assert.deepEqual(readdirSync(old), ["my own notes.txt"], "only the files of the server are gone");
  assert.equal((await move(made.path)).status, 409, "there is a NetStick folder already");
  await stop();

  await start();
  assert.equal((await get("/api/settings")).dataFolder.path, target, "also after a restart");
  await stop();
});
