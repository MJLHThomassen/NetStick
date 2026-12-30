// Runs the firmware in an emulator and syncs it with a real server.
//
//   node tools/qemu-test.ts <build folder>
//
// Build the firmware with boards/qemu.defaults first. You need Docker, and `npm install` in server/.
import assert from "node:assert/strict";
import { execFileSync, spawn } from "node:child_process";
import { createHash, randomBytes } from "node:crypto";
import { createWriteStream, mkdtempSync, rmSync } from "node:fs";
import { createServer, connect, type AddressInfo, type Socket } from "node:net";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { buildApp } from "../../server/src/app.ts";

const IMAGE = "espressif/idf:v5.4.2";
const NAME = `netstick-qemu-${process.pid}`;
const WEB = "http://127.0.0.1:8180";
const DRIVE = "http://127.0.0.1:8181/files";
const PASSWORD = "correct horse battery";

const build = resolve(process.argv[2] ?? "build-qemu");
const dir = mkdtempSync(join(tmpdir(), "netstick-qemu-"));
const log = createWriteStream(join(build, "qemu.log"));
const sha256 = (data: Buffer): string => createHash("sha256").update(data).digest("hex");
const sleep = (ms: number) => new Promise((done) => setTimeout(done, ms));

async function until<T>(what: string, check: () => Promise<T | undefined | false>, seconds = 60): Promise<T> {
  for (const end = Date.now() + seconds * 1000; Date.now() < end; await sleep(300)) {
    const result = await check().catch(() => undefined);
    if (result) return result;
  }
  throw new Error(`Waited too long until ${what}`);
}

// ---- Emulator

function docker(...args: string[]): void {
  execFileSync("docker", args, { stdio: ["ignore", "ignore", "pipe"] });
}

let stopped: Promise<unknown> = Promise.resolve();

function powerOn(): void {
  const child = spawn("docker", [
    "run", "--rm", "--name", NAME, "--network", "host", "-v", `${dir}:/run-qemu`, IMAGE,
    "qemu-system-xtensa", "-nographic", "-machine", "esp32s3",
    "-drive", "file=/run-qemu/flash.bin,if=mtd,format=raw",
    "-global", "driver=timer.esp32s3.timg,property=wdt_disable,value=true",
    "-nic", "user,model=open_eth,hostfwd=tcp:127.0.0.1:8180-:80,hostfwd=tcp:127.0.0.1:8181-:81",
  ]);
  child.stdout.pipe(log, { end: false });
  child.stderr.pipe(log, { end: false });
  stopped = new Promise((done) => child.on("exit", done));
}

/** Cut the power, without any warning for the firmware. */
async function powerOff(): Promise<void> {
  docker("kill", NAME);
  await stopped;
}

// ---- Server, with a proxy that can break connections

let setupCode = "";
const app = await buildApp(
  { port: 0, host: "127.0.0.1", dataDir: join(dir, "server"), maxUploadBytes: 1 << 24, trustProxyHops: 0, pollSeconds: 5 },
  { announceSetupCode: (code) => (setupCode = code) },
);

const url = await app.listen({ port: 0, host: "127.0.0.1" });
let cookie = "";
let cutAfter = Infinity;
let cuts = 0;
let offline = false;
const sockets = new Set<Socket>();
const proxy = createServer((stick) => {
  if (offline) return void stick.destroy();
  const server = connect(Number(new URL(url).port), "127.0.0.1");
  sockets.add(stick);
  stick.pipe(server);
  server.on("data", (data) => {
    if (data.length > cutAfter) {
      stick.end(data.subarray(0, cutAfter));
      server.destroy();
      cutAfter = Infinity;
      cuts++;
    } else {
      cutAfter -= data.length;
      stick.write(data);
    }
  });
  for (const [a, b] of [[stick, server], [server, stick]] as const) {
    a.on("error", () => b.destroy());
    a.on("close", () => b.destroy());
  }
});
await new Promise<void>((done) => proxy.listen(0, "127.0.0.1", done));
const address = `http://10.0.2.2:${(proxy.address() as AddressInfo).port}`;

async function call(method: string, path: string, body?: unknown): Promise<any> {
  const raw = Buffer.isBuffer(body);
  const response = await fetch(url + path, {
    method,
    headers: {
      "x-netstick": "1",
      cookie,
      ...(body === undefined ? {} : { "content-type": raw ? "application/octet-stream" : "application/json" }),
    },
    body: body === undefined ? undefined : raw ? new Uint8Array(body) : JSON.stringify(body),
  });
  const set = response.headers.get("set-cookie");
  if (set) cookie = set.split(";")[0]!;
  const text = await response.text();
  assert.ok(response.ok, `${method} ${path}: ${response.status} ${text}`);
  return text ? JSON.parse(text) : null;
}

// ---- What should be on the drive

const expected = new Map<string, string>();

async function upload(folder: number, folderPath: string, name: string, data: Buffer): Promise<number> {
  const file = await call("POST", `/api/files?folder=${folder}&name=${encodeURIComponent(name)}&replace=1`, data);
  expected.set(`${folderPath}/${name}`, sha256(data));
  return file.id;
}

async function drive(): Promise<{ files: Map<string, string>; folders: string[] }> {
  const response = await fetch(DRIVE, { signal: AbortSignal.timeout(20_000) });
  if (!response.ok) throw new Error("The drive is busy");
  const lines = (await response.text()).trimEnd().split("\n");
  const entries = lines.filter(Boolean).map((line) => [line.slice(0, line.indexOf(" ")), line.slice(line.indexOf(" ") + 1)]);
  return {
    files: new Map(entries.filter(([kind]) => kind !== "folder").map(([sha, path]) => [path!, sha!])),
    folders: entries.filter(([kind]) => kind === "folder").map(([, path]) => path!).sort(),
  };
}

const writeOnDrive = (name: string, text: string) =>
  until(`${name} is written`, async () => (await fetch(`${DRIVE}/${name}`, { method: "POST", body: text })).ok);

const status = async () => (await fetch(`${WEB}/api/status`, { signal: AbortSignal.timeout(5000) })).json() as Promise<any>;
const postToStick = (path: string, body: unknown, type = "application/json") =>
  fetch(WEB + path, { method: "POST", headers: { "content-type": type }, body: JSON.stringify(body) });

let stickId = 0;
const onServer = async () => (await call("GET", "/api/sticks")).find((stick: any) => stick.id === stickId);

async function checkSynced(seconds = 60): Promise<void> {
  await until("the server says the stick is up to date", async () => (await onServer()).upToDate, seconds);
  const { files } = await until("the drive can be read", drive);
  assert.ok(files.delete("NETSTICK.DAT"), "the list of synced files is missing");
  assert.deepEqual([...files].sort(), [...expected].sort());
}

async function step(name: string, run: () => Promise<void>): Promise<void> {
  const start = Date.now();
  await run();
  console.log(`ok  ${name} (${((Date.now() - start) / 1000).toFixed(1)} s)`);
}

try {
  docker("run", "--rm", "-v", `${build}:/build`, "-v", `${dir}:/out`, "-w", "/build", IMAGE, "bash", "-c",
    "python -m esptool --chip esp32s3 merge_bin --fill-flash-size 4MB -o /out/flash.bin @flash_args && chmod 666 /out/flash.bin");
  await call("GET", "/api/session");
  await call("POST", "/api/setup", { code: setupCode, password: PASSWORD });
  const flowers = (await call("POST", "/api/folders", { name: "Flowers", parentId: null })).id;
  const roses = (await call("POST", "/api/folders", { name: "Rózen & co", parentId: flowers })).id;
  const added = await call("POST", "/api/sticks", { name: "Sewing room" });
  stickId = added.stick.id;
  let bigId = 0;

  powerOn();

  await step("starts and asks to be paired", async () => {
    await until("the stick asks to be paired", async () => (await status()).state === "not_paired");
  });

  await step("refuses a wrong code and bad requests", async () => {
    assert.equal((await postToStick("/api/pair", { server: address, code: "AAAA-AAAA" }, "text/plain")).status, 400);
    assert.equal((await postToStick("/api/pair", { server: "ftp://x", code: "AAAA-AAAA" })).status, 400);
    assert.equal((await postToStick("/api/setup", { ssid: "x" })).status, 403);
    assert.equal((await postToStick("/api/pair", { server: address, code: "AAAA-AAAA" })).status, 200);
    const { message } = await until("pairing failed", async () => {
      const now = await status();
      return now.state === "not_paired" && now.message.startsWith("Pairing failed") && now;
    });
    assert.match(message, /wrong or expired/);
  });

  await step("pairs and syncs files", async () => {
    await writeOnDrive("mine.txt", "This file belongs to the user");
    expected.set("mine.txt", sha256(Buffer.from("This file belongs to the user")));
    await upload(flowers, "Flowers", "empty.txt", Buffer.alloc(0));
    await upload(flowers, "Flowers", "tulip.pes", randomBytes(12_000));
    await upload(roses, "Flowers/Rózen & co", "röschen.jef", randomBytes(4096));
    await upload(roses, "Flowers/Rózen & co", "one byte.dst", Buffer.from("x"));
    await call("PUT", `/api/sticks/${stickId}/folders/${flowers}`);
    assert.equal((await postToStick("/api/pair", { server: `${address}/`, code: added.pairCode })).status, 200);
    await checkSynced();
    const stick = await onServer();
    assert.equal(stick.board, "Emulator");
    assert.ok(stick.freeBytes > 100_000 && stick.freeBytes < stick.totalBytes);
    assert.equal((await status()).name, "Sewing room");
  });

  await step("can't be paired again without the button", async () => {
    assert.equal((await postToStick("/api/pair", { server: address, code: "AAAA-AAAA" })).status, 403);
  });

  await step("continues a download after the connection was lost", async () => {
    cutAfter = 20_000;
    bigId = await upload(flowers, "Flowers", "big.jef", randomBytes(60_000));
    await checkSynced();
    assert.equal(cuts, 1);
  });

  await step("replaces a file that only fits after the old one is gone", async () => {
    await upload(flowers, "Flowers", "big.jef", randomBytes(170_000));
    await checkSynced(120);
  });

  await step("reports a file that doesn't fit, and still syncs the others", async () => {
    const huge = await upload(flowers, "Flowers", "a huge file.bin", randomBytes(400_000));
    await upload(flowers, "Flowers", "small.txt", Buffer.from("small"));
    await until("the error is reported", async () => /Not enough room for Flowers\/a huge file.bin/.test((await onServer()).error));
    expected.delete("Flowers/a huge file.bin");
    const { files } = await until("the drive can be read", drive);
    assert.equal(files.get("Flowers/small.txt"), expected.get("Flowers/small.txt"));
    await call("DELETE", `/api/files/${huge}`);
    await checkSynced();
  });

  await step("doesn't overwrite a file from the user", async () => {
    await writeOnDrive("Flowers/clash.txt", "from the user");
    const clash = await upload(flowers, "Flowers", "clash.txt", Buffer.from("from the server"));
    await until("the error is reported", async () => /already on the stick/.test((await onServer()).error));
    expected.set("Flowers/clash.txt", sha256(Buffer.from("from the user")));
    await call("DELETE", `/api/files/${clash}`);
    await checkSynced();
  });

  await step("keeps its files when the server is off, also after a restart", async () => {
    offline = true;
    for (const socket of sockets) socket.destroy();
    await until("the stick notices", async () => (await status()).state === "offline");
    await powerOff();
    powerOn();
    await until("the stick started", async () => (await status()).state === "offline");
    const { files } = await until("the drive can be read", drive);
    files.delete("NETSTICK.DAT");
    assert.deepEqual([...files].sort(), [...expected].sort());
    offline = false;
    await until("the stick is back", async () => (await status()).state === "ok");
  });

  await step("removes files and empty folders, but not the user's files", async () => {
    await call("DELETE", `/api/files/${bigId}`);
    expected.delete("Flowers/big.jef");
    await call("DELETE", `/api/folders/${roses}`);
    for (const path of [...expected.keys()]) if (path.startsWith("Flowers/Rózen")) expected.delete(path);
    await checkSynced();
    assert.deepEqual((await drive()).folders, ["Flowers"]);
  });

  await step("survives power cuts during updates", async () => {
    for (let cut = 0; cut < 15; cut++) {
      for (let i = 0; i < 8; i++) await upload(flowers, "Flowers", `file ${i}.pes`, randomBytes(1000 + Math.floor(Math.random() * 8_000)));
      await until("the update starts", async () => (await status()).state === "updating", 30);
      await sleep(Math.random() * 4000);
      await powerOff();
      powerOn();
    }
    await checkSynced(120);
  });

  await step("stops when it is removed from the server", async () => {
    await call("DELETE", `/api/sticks/${stickId}`);
    const now = await until("the stick notices", async () => {
      const answer = await status();
      return answer.state === "removed" && answer;
    });
    assert.equal(now.mayPair, true);
    const { files } = await until("the drive can be read", drive);
    files.delete("NETSTICK.DAT");
    assert.deepEqual([...files].sort(), [...expected].sort());
  });
  console.log("All tests passed");
} catch (error) {
  console.error(error);
  console.error(await status().catch(() => "The stick doesn't answer"));
  console.error(`See ${join(build, "qemu.log")}`);
  process.exitCode = 1;
} finally {
  await powerOff().catch(() => {});
  for (const socket of sockets) socket.destroy();
  proxy.close();
  await app.close();
  if (!process.exitCode) rmSync(dir, { recursive: true, force: true });
}
