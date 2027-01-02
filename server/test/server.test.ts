import assert from "node:assert/strict";
import { execFile } from "node:child_process";
import { once } from "node:events";
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from "node:fs";
import { type IncomingMessage, request } from "node:http";
import { request as httpsRequest } from "node:https";
import type { AddressInfo } from "node:net";
import { tmpdir } from "node:os";
import { dirname, join } from "node:path";
import { DatabaseSync } from "node:sqlite";
import { text } from "node:stream/consumers";
import { after, test } from "node:test";
import { promisify } from "node:util";
import { buildApp } from "../src/app.ts";
import { openDatabase } from "../src/db.ts";
import { FirmwareUpdates } from "../src/firmware-updates.ts";
import { Firmware } from "../src/firmware.ts";
import { getCertificate, startHttps } from "../src/https.ts";
import { Library } from "../src/library.ts";
import { Log } from "../src/log.ts";
import { startPairing } from "../src/pairing.ts";
import { Sticks } from "../src/sticks.ts";
import { isNewer } from "../src/versions.ts";
import { isThisComputer, namesFromNetsh, namesFromNetworksetup, namesFromNmcli } from "../src/wifi-networks.ts";
import { loadAssets } from "../tools/mock-stick/assets.ts";
import { buildScreen } from "../tools/mock-stick/build-screen.ts";
import { StickPage } from "../tools/mock-stick/page.ts";
import { SimStick } from "../tools/sim-stick.ts";
import { startReleases } from "./releases.ts";

const { version } = JSON.parse(readFileSync(new URL("../package.json", import.meta.url), "utf8"));
const PASSWORD = "correct horse battery";
const cleanups: (() => Promise<unknown> | void)[] = [];
after(async () => {
  for (const cleanup of cleanups.reverse()) await cleanup();
});

function tempDir(): string {
  const dir = mkdtempSync(join(tmpdir(), "netstick-"));
  cleanups.push(() => rmSync(dir, { recursive: true, force: true }));
  return dir;
}

const sticksOf = (db: DatabaseSync, library: Library) =>
  new Sticks(db, library, new Firmware(db, ""), new FirmwareUpdates(db, new Log(db)), 30, new Log(db));

async function startServer(options: { signIn?: boolean; maxUploadBytes?: number; firmwareUrl?: string } = {}) {
  const dataDir = tempDir();
  let setupCode = "";
  const app = await buildApp(
    { port: 0, publicPort: 8090, httpsPort: 0, publicHttpsPort: 7843, host: "127.0.0.1", dataDir, maxUploadBytes: options.maxUploadBytes ?? 1 << 20, trustProxyHops: 0, pollSeconds: 30, firmwareUrl: options.firmwareUrl ?? "" },
    { announceSetupCode: (code) => (setupCode = code ?? setupCode) },
  );
  cleanups.push(() => app.close());
  const url = await app.listen({ port: 0, host: "127.0.0.1" });
  let cookie = "";

  async function call(method: string, path: string, body?: unknown, headers: Record<string, string> = {}) {
    const raw = Buffer.isBuffer(body);
    const response = await fetch(url + path, {
      method,
      headers: {
        "x-netstick": "1",
        cookie,
        ...(body === undefined ? {} : { "content-type": raw ? "application/octet-stream" : "application/json" }),
        ...headers,
      },
      body: body === undefined ? undefined : raw ? new Uint8Array(body) : JSON.stringify(body),
    });
    const set = response.headers.get("set-cookie");
    if (set) cookie = set.split(";")[0]!;
    const text = await response.text();
    let json: any = null;
    try {
      json = JSON.parse(text);
    } catch {}
    return { status: response.status, json, text, headers: response.headers };
  }

  if (options.signIn !== false) {
    await call("GET", "/api/session");
    assert.equal((await call("POST", "/api/setup", { code: setupCode, password: PASSWORD })).status, 200);
  }
  const folder = async (name: string, parentId: number | null = null): Promise<number> => {
    const answer = await call("POST", "/api/folders", { name, parentId });
    assert.equal(answer.status, 201, answer.text);
    return answer.json.id;
  };
  const upload = (name: string, text: string, folderId: number | null = null, replace = false) =>
    call("POST", `/api/files?folder=${folderId ?? ""}&name=${encodeURIComponent(name)}${replace ? "&replace=1" : ""}`, Buffer.from(text));
  const pairedStick = async (name: string, capacity?: number) => {
    const { json } = await call("POST", "/api/sticks", { name });
    const sim = new SimStick(url, tempDir(), capacity);
    assert.equal(await sim.pair(json.pairCode), name);
    return { id: json.stick.id as number, sim };
  };
  const blobs = () => readdirSync(join(dataDir, "files"), { recursive: true, withFileTypes: true }).filter((e) => e.isFile()).length;
  return { url, call, folder, upload, pairedStick, blobs, dataDir, cookie: () => cookie, setupCode: () => setupCode };
}

const drive = (sim: SimStick): string[] =>
  readdirSync(sim.drive, { recursive: true, withFileTypes: true })
    .filter((entry) => entry.isFile())
    .map((entry) => join(entry.parentPath, entry.name).slice(sim.drive.length + 1))
    .sort();

test("setup works once, with the setup code", async () => {
  const s = await startServer({ signIn: false });
  assert.deepEqual((await s.call("GET", "/api/session")).json, { setupNeeded: true, signedIn: false });
  assert.equal((await s.call("POST", "/api/setup", { code: "WRONGONE", password: PASSWORD })).status, 403);
  assert.equal((await s.call("POST", "/api/setup", { code: s.setupCode(), password: "short" })).status, 400);
  assert.equal((await s.call("POST", "/api/setup", { code: s.setupCode().toLowerCase(), password: PASSWORD })).status, 200);
  assert.deepEqual((await s.call("GET", "/api/session")).json, { setupNeeded: false, signedIn: true, version });
  assert.equal((await s.call("POST", "/api/setup", { code: s.setupCode(), password: PASSWORD })).status, 409);
});

test("private routes need a session", async () => {
  const s = await startServer();
  await s.call("POST", "/api/logout");
  for (const [method, path] of [
    ["GET", "/api/library"], ["POST", "/api/folders"], ["PATCH", "/api/folders/1"], ["DELETE", "/api/folders/1"],
    ["POST", "/api/files?name=a"], ["GET", "/api/files/1/content"], ["PATCH", "/api/files/1"], ["DELETE", "/api/files/1"],
    ["GET", "/api/sticks"], ["POST", "/api/sticks"], ["PATCH", "/api/sticks/1"], ["DELETE", "/api/sticks/1"],
    ["POST", "/api/sticks/1/pair-code"], ["PUT", "/api/sticks/1/folders/1"], ["DELETE", "/api/sticks/1/files/1"],
    ["PUT", "/api/sticks/1/root"], ["DELETE", "/api/sticks/1/root"],
    ["PUT", "/api/sticks/1/contents"], ["PUT", "/api/sticks/1/left-out"], ["POST", "/api/sticks/1/restore"], ["GET", "/api/sticks/1/own-files"],
    ["PATCH", "/api/sticks/1/device"], ["POST", "/api/sticks/1/open"], ["GET", "/api/firmware"], ["GET", "/api/firmware/x"], ["GET", "/api/wifi-networks"], ["GET", "/api/mock-stick"], ["POST", "/api/sticks/1/firmware"], ["DELETE", "/api/sticks/1/firmware"], ["POST", "/api/sticks/1/copies"], ["GET", "/api/copies/1"], ["GET", "/api/copies/1/content"], ["POST", "/api/copies/1/library"], ["DELETE", "/api/copies/1"],
    ["GET", "/api/device/tasks"], ["POST", "/api/device/tasks/1"], ["POST", "/api/device/tasks/1/start"], ["POST", "/api/device/tasks/1/progress"], ["POST", "/api/device/files?path=a"], ["POST", "/api/device/settings"],
    ["GET", "/api/trash"], ["DELETE", "/api/trash"], ["POST", "/api/trash/1/restore"],
    ["POST", "/api/password"], ["GET", "/api/device/manifest"], ["GET", "/api/device/files/x"], ["POST", "/api/device/status"], ["POST", "/api/device/own-files"], ["POST", "/api/device/progress"],
  ] as const) {
    assert.equal((await s.call(method, path)).status, 401, `${method} ${path}`);
  }
  assert.equal((await s.call("POST", "/api/login", { password: PASSWORD })).status, 200);
  assert.equal((await s.call("GET", "/api/library")).status, 200);
});

test("requests without the X-NetStick header are refused", async () => {
  const s = await startServer();
  assert.equal((await s.call("POST", "/api/folders", { name: "x" }, { "x-netstick": "" })).status, 403);
});

test("login is blocked after 10 wrong passwords", async () => {
  const s = await startServer();
  for (let i = 0; i < 10; i++) assert.equal((await s.call("POST", "/api/login", { password: "nope" })).status, 401);
  assert.equal((await s.call("POST", "/api/login", { password: PASSWORD })).status, 429);
});

test("changing the password signs out other browsers", async () => {
  const s = await startServer();
  const before = await s.call("POST", "/api/login", { password: PASSWORD });
  const oldCookie = before.headers.get("set-cookie")!.split(";")[0]!;
  assert.equal((await s.call("POST", "/api/password", { current: "no", password: "another long one" })).status, 403);
  assert.equal((await s.call("POST", "/api/password", { current: PASSWORD, password: "another long one" })).status, 200);
  assert.equal((await s.call("GET", "/api/library")).status, 200);
  assert.equal((await s.call("GET", "/api/library", undefined, { cookie: oldCookie })).status, 401);
});

test("invalid and duplicate names are refused", async () => {
  const s = await startServer();
  for (const name of ["", "  ", "a/b", "..", ".", "con", "NUL.txt", "a:b", "end.", "x".repeat(96), "tab\tname"]) {
    assert.equal((await s.call("POST", "/api/folders", { name })).status, 400, JSON.stringify(name));
  }
  await s.folder("Roses");
  assert.equal((await s.call("POST", "/api/folders", { name: "ROSES" })).status, 409);
  assert.equal((await s.upload("roses", "a file with a folder's name")).status, 409);
});

test("upload, replace and delete files", async () => {
  const s = await startServer({ maxUploadBytes: 1000 });
  const first = await s.upload("rose.pes", "one");
  assert.equal(first.status, 201);
  assert.equal((await s.upload("Rose.PES", "two")).status, 409);
  const replaced = await s.upload("Rose.PES", "two", null, true);
  assert.equal(replaced.json.id, first.json.id);
  assert.equal((await s.call("GET", `/api/files/${first.json.id}/content`)).text, "two");
  assert.equal(s.blobs(), 1, "the replaced contents are gone");
  assert.equal((await s.upload("big.pes", "x".repeat(1001))).status, 413);
  assert.equal((await s.upload("empty.txt", "")).status, 201);

  const copy = await s.upload("copy.pes", "two");
  assert.equal(s.blobs(), 2);
  await s.call("DELETE", `/api/files/${first.json.id}`);
  assert.equal((await s.call("GET", `/api/files/${copy.json.id}/content`)).text, "two", "still used by the copy");
  await s.call("DELETE", `/api/files/${copy.json.id}`);
  assert.equal(s.blobs(), 2, "deleted files are kept in the trash");
  assert.equal((await s.call("DELETE", "/api/trash")).status, 204);
  assert.equal(s.blobs(), 1);
  assert.deepEqual(readdirSync(join(s.dataDir, "incoming")), []);
});

test("move and delete folders", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  const b = await s.folder("b", a);
  await s.upload("deep.pes", "deep", b);
  assert.equal((await s.call("PATCH", `/api/folders/${a}`, { parentId: b })).status, 400);
  assert.equal((await s.call("PATCH", `/api/folders/${a}`, { parentId: a })).status, 400);
  assert.equal((await s.call("PATCH", `/api/folders/${b}`, { parentId: null, name: "B2" })).json.name, "B2");
  assert.equal((await s.call("PATCH", `/api/folders/${b}`, { parentId: a })).status, 200);
  assert.equal((await s.call("DELETE", `/api/folders/${a}`)).status, 200);
  assert.deepEqual((await s.call("GET", "/api/library")).json.files, []);
  await s.call("DELETE", "/api/trash");
  assert.equal(s.blobs(), 0);
});

test("restore a deleted folder with its files and sticks", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  const b = await s.folder("b", a);
  await s.upload("deep.pes", "deep", b);
  const early = (await s.upload("early.pes", "early", b)).json;
  const { id, sim } = await s.pairedStick("One");
  await s.call("PUT", `/api/sticks/${id}/folders/${a}`);
  await s.call("DELETE", `/api/files/${early.id}`);
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/b/deep.pes"]);

  const { trashId } = (await s.call("DELETE", `/api/folders/${a}`)).json;
  await sim.sync();
  assert.deepEqual(drive(sim), []);
  assert.deepEqual((await s.call("GET", "/api/sticks")).json[0].folderIds, []);
  const [folder, file] = (await s.call("GET", "/api/trash")).json;
  assert.deepEqual([folder.name, folder.kind, folder.fileCount, folder.bytes], ["a", "folder", 1, 4]);
  assert.equal(file.name, "early.pes");

  assert.deepEqual((await s.call("POST", `/api/trash/${trashId}/restore`)).json, { kind: "folder", id: a, name: "a" });
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/b/deep.pes"], "the file that was deleted earlier stays deleted");
  assert.equal((await s.call("POST", `/api/trash/${trashId}/restore`)).status, 404);
  await s.call("POST", `/api/trash/${file.id}/restore`);
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/b/deep.pes", "a/b/early.pes"]);
});

test("restore when the name is taken or the folder is gone", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  const one = (await s.upload("rose.pes", "one", a)).json;
  const first = (await s.call("DELETE", `/api/files/${one.id}`)).json.trashId;
  assert.equal((await s.upload("rose.pes", "two", a)).status, 201, "the name is free again");
  assert.equal((await s.call("POST", `/api/trash/${first}/restore`)).json.name, "rose-2.pes");
  const second = (await s.call("DELETE", `/api/files/${one.id}`)).json.trashId;
  await s.call("DELETE", `/api/folders/${a}`);
  await s.call("POST", `/api/trash/${second}/restore`);
  const { files } = (await s.call("GET", "/api/library")).json;
  assert.deepEqual(files.map((file: any) => [file.name, file.folderId]), [["rose-2.pes", null]]);
  await s.call("DELETE", "/api/trash");
  assert.equal((await s.call("GET", `/api/files/${one.id}/content`)).text, "one");
  assert.equal(s.blobs(), 1);
});

test("deleted files are removed after 30 days", async () => {
  const s = await startServer();
  const old = (await s.upload("old.pes", "old")).json;
  const recent = (await s.upload("recent.pes", "recent")).json;
  await s.call("DELETE", `/api/files/${old.id}`);
  await s.call("DELETE", `/api/files/${recent.id}`);
  const db = new DatabaseSync(join(s.dataDir, "netstick.db"));
  db.prepare("UPDATE trash SET deleted_at = ? WHERE item_id = ?").run(Date.now() - 31 * 24 * 3600 * 1000, old.id);
  new Library(db, s.dataDir, new Log(db)).emptyTrash(Date.now() - 30 * 24 * 3600 * 1000);
  db.close();
  assert.deepEqual((await s.call("GET", "/api/trash")).json.map((item: any) => item.name), ["recent.pes"]);
  assert.equal(s.blobs(), 1);
});

test("a database from the first version is upgraded", () => {
  const dir = tempDir();
  const db = openDatabase(dir);
  db.exec(`DROP INDEX folder_names; DROP INDEX file_names; DROP INDEX folder_trash; DROP INDEX file_trash;
    ALTER TABLE folders DROP COLUMN trash_id; ALTER TABLE files DROP COLUMN trash_id; DROP TABLE trash;
    ALTER TABLE sticks DROP COLUMN root;
    ALTER TABLE sticks DROP COLUMN mirror; ALTER TABLE sticks DROP COLUMN deleted_at;
    DROP TABLE stick_folders_left_out; DROP TABLE stick_files_left_out;
    ALTER TABLE sticks DROP COLUMN root_left_out; ALTER TABLE sticks DROP COLUMN own_files; ALTER TABLE sticks DROP COLUMN own_count; ALTER TABLE sticks DROP COLUMN own_at;
    ALTER TABLE sticks DROP COLUMN device; ALTER TABLE sticks DROP COLUMN firmware_update; DROP TABLE logs; PRAGMA user_version = 1;
    CREATE UNIQUE INDEX folder_names ON folders (ifnull(parent_id, 0), name_key);
    CREATE UNIQUE INDEX file_names ON files (ifnull(folder_id, 0), name_key);
    INSERT INTO folders (name, name_key) VALUES ('Roses', 'roses');
    INSERT INTO sticks (name) VALUES ('One'); INSERT INTO stick_folders VALUES (1, 1);`);
  db.close();
  const upgraded = openDatabase(dir);
  const library = new Library(upgraded, dir, new Log(upgraded));
  assert.equal(library.folders()[0]!.name, "Roses");
  library.restore(library.deleteFolder(1));
  assert.deepEqual(sticksOf(upgraded, library).get(1).folderIds, [1]);
  upgraded.close();
});

test("log what happens, without passwords and codes", async () => {
  const s = await startServer();
  const flowers = await s.folder("Flowers");
  const rose = (await s.upload("rose.pes", "rose", flowers)).json;
  await s.call("PATCH", `/api/files/${rose.id}`, { name: "tulip.pes" });
  await s.call("POST", "/api/login", { password: "a wrong password" });
  const { id, sim } = await s.pairedStick("Sewing room");
  await s.call("PUT", `/api/sticks/${id}/folders/${flowers}`);
  await sim.sync();

  const all = (await s.call("GET", "/api/logs")).json;
  const texts = all.lines.map((line: any) => line.text);
  for (const text of ["Folder Flowers made", "Flowers/rose.pes added, 4 B", "Flowers/rose.pes is now Flowers/tulip.pes", "Sewing room: Flowers chosen for this stick", "Sewing room: Synced"]) {
    assert.ok(texts.includes(text), `${text} is not in ${texts.join("\n")}`);
  }
  assert.ok(!JSON.stringify(all).includes("a wrong password"));
  const problems = (await s.call("GET", "/api/logs?levels=warning,error")).json.lines;
  assert.deepEqual(problems.map((line: any) => line.text.split(" from ")[0]), ["Wrong password"]);
  assert.equal((await s.call("GET", "/api/logs?search=TULIP")).json.lines.length, 1);
  assert.equal((await s.call("GET", `/api/logs?seen=${all.newestId}`)).json.lines, null, "nothing new");
  const ids = async (query: string) => (await s.call("GET", `/api/logs?${query}`)).json.lines.map((line: any) => line.id);
  const newestFirst = all.lines.map((line: any) => line.id);
  assert.deepEqual(await ids("ascending=1"), newestFirst.toReversed());
  assert.equal((await ids("sort=level"))[0], problems[0].id);
  assert.equal((await ids("sort=level&ascending=1")).at(-1), problems[0].id);
  assert.deepEqual(await ids("limit=2"), newestFirst.slice(0, 2));
  assert.deepEqual(await ids("levels="), []);
  assert.deepEqual(await ids(`to=${all.lines.at(-1).at - 1}`), []);
  assert.equal((await ids(`from=${all.lines.at(-1).at}&to=${all.lines[0].at}`)).length, newestFirst.length);

  const file = await s.call("GET", "/api/logs/file?zone=Asia/Tokyo");
  assert.match(file.text, /Folder Flowers made/);
  assert.equal(file.text.slice(0, 13), new Date(all.lines.at(-1).at + 9 * 3600_000).toISOString().slice(0, 13).replace("T", " "));
  assert.match(file.headers.get("content-disposition")!, /"netstick-log-server-\d{4}-\d\d-\d\d-\d{4}\.txt"/);
  assert.equal((await s.call("GET", "/api/logs/file?zone=Nowhere")).status, 400);

  const live = (headers: Record<string, string>) => new WebSocket(s.url.replace("http", "ws") + "/api/logs/live", { headers } as any);
  const isRefused = (socket: WebSocket) => new Promise((resolve) => ((socket.onerror = () => resolve(true)), (socket.onopen = () => resolve(false))));
  assert.ok(await isRefused(live({ origin: s.url })), "not signed in");
  assert.ok(await isRefused(live({ origin: "http://other.example", cookie: s.cookie() })), "another website");
  const socket = live({ origin: s.url, cookie: s.cookie() });
  await once(socket, "open");
  const message = once(socket, "message");
  await s.folder("Birds");
  const line = JSON.parse((await message)[0].data);
  assert.deepEqual(line, (await s.call("GET", "/api/logs?limit=1")).json.lines[0]);
  const closed = once(socket, "close");
  await s.call("POST", "/api/logout");
  await closed;

  const page = await startPage(sim);
  assert.equal((await page.call("GET", "/api/logs?after=0")).status, 401);
  await page.call("POST", "/mock/button", { held: 0, released: true });
  await page.getAccess();
  const own = (await page.call("GET", "/api/logs?after=1")).data.toString().trimEnd().split("\n").map((line) => JSON.parse(line).text);
  assert.ok(own.includes("Flowers/tulip.pes saved"), own.join("\n"));
  const afterRestart = (await page.call("GET", "/api/logs?after=1000")).data.toString();
  assert.equal(afterRestart, (await page.call("GET", "/api/logs?after=0")).data.toString(), "all lines if the numbers started again");
});

test("sync the files in the root", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  await s.upload("inside.pes", "inside", a);
  const loose = (await s.upload("loose.pes", "loose")).json;
  const { id, sim } = await s.pairedStick("One");
  await s.call("PUT", `/api/sticks/${id}/files/${loose.id}`);
  assert.equal((await s.call("PUT", `/api/sticks/${id}/root`)).json.root, true);
  await s.upload("later.pes", "later");
  await sim.sync();
  assert.deepEqual(drive(sim), ["later.pes", "loose.pes"], "without the folders");
  await s.call("PATCH", `/api/files/${loose.id}`, { folderId: a });
  assert.equal((await s.call("DELETE", `/api/sticks/${id}/root`)).json.root, false);
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/loose.pes"], "chosen by itself");
});

test("sync shared and separate folders", async () => {
  const s = await startServer();
  const shared = await s.folder("Shared");
  const own = await s.folder("Only one");
  await s.upload("rose.pes", "rose", shared);
  const tulip = (await s.upload("tulip.pes", "tulip", own)).json;
  const loose = (await s.upload("loose.txt", "loose")).json;
  const one = await s.pairedStick("One");
  const two = await s.pairedStick("Two");
  await s.call("PUT", `/api/sticks/${one.id}/folders/${shared}`);
  await s.call("PUT", `/api/sticks/${two.id}/folders/${shared}`);
  await s.call("PUT", `/api/sticks/${one.id}/folders/${own}`);
  await s.call("PUT", `/api/sticks/${two.id}/files/${loose.id}`);
  assert.equal((await s.call("GET", "/api/sticks")).json[0].upToDate, false);

  await one.sim.sync();
  await two.sim.sync();
  assert.deepEqual(drive(one.sim), ["Only one/tulip.pes", "Shared/rose.pes"]);
  assert.deepEqual(drive(two.sim), ["Shared/rose.pes", "loose.txt"]);
  assert.equal(await one.sim.sync(), null, "nothing new the second time");
  const [stick] = (await s.call("GET", "/api/sticks")).json;
  assert.equal(stick.upToDate, true);
  assert.equal(stick.online, true);
  assert.equal(stick.fileCount, 2);

  await s.upload("rose.pes", "a better rose", shared, true);
  await s.call("PATCH", `/api/files/${tulip.id}`, { name: "tulips.pes" });
  await one.sim.sync();
  assert.deepEqual(drive(one.sim), ["Only one/tulips.pes", "Shared/rose.pes"]);
  assert.equal(readFileSync(join(one.sim.drive, "Shared/rose.pes"), "utf8"), "a better rose");
  await s.call("DELETE", `/api/sticks/${one.id}/folders/${shared}`);
  await one.sim.sync();
  assert.deepEqual(drive(one.sim), ["Only one/tulips.pes"]);
  assert.equal(existsSync(join(one.sim.drive, "Shared")), false, "the empty folder is gone too");
});

test("a stick can only download its own files", async () => {
  const s = await startServer();
  const file = (await s.upload("secret.pes", "secret")).json;
  const { json } = await s.call("POST", "/api/sticks", { name: "One" });
  const token = (await s.call("POST", "/api/device/pair", { ...(await startPairing(json.pairCode)).request })).json.token;
  const headers = { authorization: `Bearer ${token}` };
  assert.equal((await s.call("GET", `/api/device/files/${file.sha256}`, undefined, headers)).status, 404);
  await s.call("PUT", `/api/sticks/${json.stick.id}/files/${file.id}`);
  assert.equal((await s.call("GET", `/api/device/files/${file.sha256}`, undefined, headers)).text, "secret");
  const rest = await s.call("GET", `/api/device/files/${file.sha256}`, undefined, { ...headers, range: "bytes=2-" });
  assert.deepEqual([rest.status, rest.text, rest.headers.get("content-range")], [206, "cret", "bytes 2-5/6"]);
  assert.equal((await s.call("GET", `/api/device/files/${file.sha256}`, undefined, { ...headers, range: "bytes=6-" })).status, 416);
  await s.call("DELETE", `/api/sticks/${json.stick.id}`);
  assert.equal((await s.call("GET", "/api/device/manifest", undefined, headers)).status, 401);
});

test("pairing codes work once and replace the old pairing", async () => {
  const s = await startServer();
  const { json } = await s.call("POST", "/api/sticks", { name: "One" });
  const first = await s.call("POST", "/api/device/pair", { ...(await startPairing(json.pairCode)).request });
  assert.equal(first.status, 200);
  assert.equal((await s.call("POST", "/api/device/pair", { ...(await startPairing(json.pairCode)).request })).status, 403);
  const old = { authorization: `Bearer ${first.json.token}` };
  const again = await s.call("POST", `/api/sticks/${json.stick.id}/pair-code`);
  assert.equal((await s.call("GET", "/api/device/manifest", undefined, old)).status, 200, "works until the new code is used");
  assert.equal((await s.call("POST", "/api/device/pair", { ...(await startPairing(again.json.pairCode)).request })).status, 200);
  assert.equal((await s.call("GET", "/api/device/manifest", undefined, old)).status, 401);
});

test("a stick disconnects itself and is paired again", async () => {
  const s = await startServer();
  const folder = (await s.call("POST", "/api/folders", { name: "Flowers" })).json.id;
  const { json } = await s.call("POST", "/api/sticks", { name: "One" });
  await s.call("PUT", `/api/sticks/${json.stick.id}/folders/${folder}`);
  const { token } = (await s.call("POST", "/api/device/pair", { ...(await startPairing(json.pairCode)).request })).json;
  const auth = { authorization: `Bearer ${token}` };
  assert.equal((await s.call("POST", "/api/device/disconnect", {}, auth)).status, 204);
  assert.equal((await s.call("POST", "/api/device/disconnect", {}, auth)).status, 401);
  const find = async () => (await s.call("GET", "/api/sticks")).json.find((stick: { id: number }) => stick.id === json.stick.id);
  const gone = await find();
  assert.equal(gone.paired, false);
  assert.ok(gone.lastSeenAt);
  assert.deepEqual(gone.folderIds, [folder]);
  const { pairCode } = (await s.call("POST", `/api/sticks/${json.stick.id}/pair-code`)).json;
  assert.equal((await s.call("POST", "/api/device/pair", { ...(await startPairing(pairCode)).request })).status, 200);
  assert.deepEqual((await find()).folderIds, [folder]);
});

test("folders on the stick, base folder and skipped files", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  const b = await s.folder("b");
  const roses1 = await s.folder("Roses", a);
  const roses2 = await s.folder("roses", b);
  await s.upload("1.jef", "1", roses1);
  await s.upload("2.jef", "2", roses2);
  const { id, sim } = await s.pairedStick("One");
  await s.call("PUT", `/api/sticks/${id}/folders/${roses1}`);
  await s.call("PUT", `/api/sticks/${id}/folders/${roses2}`);
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/Roses/1.jef", "b/roses/2.jef"]);

  assert.equal((await s.call("PATCH", `/api/sticks/${id}`, { basePath: "a/b/c/d" })).status, 400);
  assert.equal((await s.call("PATCH", `/api/sticks/${id}`, { basePath: "/EMB/Embf/" })).json.basePath, "EMB/Embf");
  await sim.sync();
  assert.deepEqual(drive(sim), [], "more than 3 folders deep");
  assert.equal((await s.call("PATCH", `/api/sticks/${id}`, { basePath: "EMB" })).json.basePath, "EMB");
  await sim.sync();
  assert.deepEqual(drive(sim), ["EMB/a/Roses/1.jef", "EMB/b/roses/2.jef"]);

  // This is 4 folders deep, the maximum is 3.
  const deep = await s.folder("Deep", roses1);
  await s.upload("3.jef", "3", deep);
  const stick = (await s.call("GET", "/api/sticks")).json[0];
  assert.deepEqual(stick.skipped.map((item: any) => item.path), ["EMB/a/Roses/Deep/3.jef"]);
  assert.equal(stick.fileCount, 2);
});

test("mirror the whole server", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  const b = await s.folder("b", a);
  await s.upload("loose.pes", "loose");
  const chosen = (await s.upload("deep.pes", "deep", b)).json;
  const { id, sim } = await s.pairedStick("One");
  await s.call("PUT", `/api/sticks/${id}/files/${chosen.id}`);
  const stick = (await s.call("PATCH", `/api/sticks/${id}`, { mirror: true })).json;
  assert.deepEqual([stick.mirror, stick.fileCount, stick.fileIds], [true, 2, [chosen.id]]);
  await s.upload("later.pes", "later", a);
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/b/deep.pes", "a/later.pes", "loose.pes"]);
  await s.call("PATCH", `/api/sticks/${id}`, { mirror: false });
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/b/deep.pes"], "the old choice is back");
});

test("choose everything for a stick in one go", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  const b = await s.folder("b");
  const gone = await s.folder("gone");
  const one = (await s.upload("1.pes", "1", a)).json;
  await s.upload("2.pes", "2", a);
  await s.upload("3.pes", "3", b);
  await s.upload("4.pes", "4", gone);
  const { id, sim } = await s.pairedStick("One");
  const choose = (body: unknown) => s.call("PUT", `/api/sticks/${id}/contents`, body);
  assert.equal((await choose({ root: false, folderIds: [a, gone], fileIds: [] })).json.fileCount, 3);
  const { trashId } = (await s.call("DELETE", `/api/folders/${gone}`)).json;
  const { json } = await choose({ root: true, folderIds: [b, 999], fileIds: [one.id] });
  assert.deepEqual([json.root, json.folderIds, json.fileIds], [true, [b], [one.id]]);
  await s.call("POST", `/api/trash/${trashId}/restore`);
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/1.pes", "b/3.pes", "gone/4.pes"], "a restored folder is still chosen");
  assert.equal((await choose({ root: true, folderIds: "all", fileIds: [] })).status, 400);
});

test("undo removing a stick", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  await s.upload("1.pes", "1", a);
  const { id, sim } = await s.pairedStick("One");
  await s.call("PUT", `/api/sticks/${id}/folders/${a}`);
  await s.call("DELETE", `/api/sticks/${id}`);
  assert.deepEqual((await s.call("GET", "/api/sticks")).json, []);
  await assert.rejects(sim.sync(), /401/);
  assert.equal((await s.call("POST", `/api/sticks/${id}/restore`)).json.name, "One");
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/1.pes"]);

  await s.call("DELETE", `/api/sticks/${id}`);
  const db = openDatabase(s.dataDir);
  sticksOf(db, new Library(db, s.dataDir, new Log(db))).emptyTrash(Date.now() + 1);
  db.close();
  assert.equal((await s.call("POST", `/api/sticks/${id}/restore`)).status, 404);
});

test("skip names that the stick uses itself", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  for (const name of ["NETSTICK.DAT", "netstick.pes", "netstick-logo.pes", "Device-Info.txt"]) await s.upload(name, name);
  await s.upload("netstick.lst", "inside", a);
  const { id, sim } = await s.pairedStick("One");
  await s.call("PUT", `/api/sticks/${id}/root`);
  await s.call("PUT", `/api/sticks/${id}/folders/${a}`);
  await sim.sync();
  assert.deepEqual(drive(sim), ["a/netstick.lst", "netstick-logo.pes"]);
  assert.equal((await s.call("GET", "/api/sticks")).json[0].skipped.length, 3);
});

test("nested assigned folders are synced once", async () => {
  const s = await startServer();
  const top = await s.folder("Top");
  const inner = await s.folder("Inner", top);
  const file = (await s.upload("x.pes", "x", inner)).json;
  const { id, sim } = await s.pairedStick("One");
  await s.call("PUT", `/api/sticks/${id}/folders/${inner}`);
  await s.call("PUT", `/api/sticks/${id}/files/${file.id}`);
  await sim.sync();
  assert.deepEqual(drive(sim), ["Top/Inner/x.pes"]);
  await s.call("PUT", `/api/sticks/${id}/folders/${top}`);
  await sim.sync();
  assert.deepEqual(drive(sim), ["Top/Inner/x.pes"]);
});

test("the user's own files are kept and errors are reported", async () => {
  const s = await startServer();
  const file = (await s.upload("rose.pes", "from the server")).json;
  const { id, sim } = await s.pairedStick("One", 1000);
  writeFileSync(join(sim.drive, "rose.pes"), "made by hand");
  await s.call("PUT", `/api/sticks/${id}/files/${file.id}`);
  await assert.rejects(sim.sync(), /was not put there/);
  assert.equal(readFileSync(join(sim.drive, "rose.pes"), "utf8"), "made by hand");
  let stick = (await s.call("GET", "/api/sticks")).json[0];
  assert.match(stick.error, /was not put there/);
  assert.equal(stick.upToDate, false);

  await s.call("PATCH", `/api/files/${file.id}`, { name: "rose2.pes" });
  await sim.sync();
  assert.deepEqual(drive(sim), ["rose.pes", "rose2.pes"]);
  stick = (await s.call("GET", "/api/sticks")).json[0];
  assert.equal(stick.error, null);
  assert.equal(stick.upToDate, true);

  const big = (await s.upload("big.pes", "x".repeat(2000))).json;
  await s.call("PUT", `/api/sticks/${id}/files/${big.id}`);
  await assert.rejects(sim.sync(), /Not enough room/);
});

test("a stick sends the files that NetStick didn't put there", async () => {
  const s = await startServer();
  const file = (await s.upload("Rose.pes", "from the server")).json;
  await s.upload("tulip.pes", "tulip");
  const { id, sim } = await s.pairedStick("One");
  assert.equal((await s.call("GET", "/api/sticks")).json[0].ownFiles, null);
  mkdirSync(join(sim.drive, "Old"));
  writeFileSync(join(sim.drive, "Old", "café.dst"), "abc");
  writeFileSync(join(sim.drive, "rose.pes"), "made by hand");
  writeFileSync(join(sim.drive, "netstick.dat"), "x");
  writeFileSync(join(sim.drive, ".hidden"), "x");
  await sim.sync();
  const own = async () => (await s.call("GET", `/api/sticks/${id}/own-files`)).json;
  assert.deepEqual(await own(), {
    files: [{ path: "Old/café.dst", size: 3, blocks: false }, { path: "rose.pes", size: 12, blocks: false }],
    count: 2,
  });

  // A chosen file with the same name can't be synced.
  await s.call("PUT", `/api/sticks/${id}/files/${file.id}`);
  assert.equal((await own()).files[1].blocks, true);

  // Synced files are not in the list, and changes on the drive are sent too.
  rmSync(join(sim.drive, "rose.pes"));
  await sim.sync();
  await sim.sync();
  assert.deepEqual((await own()).files.map((entry: { path: string }) => entry.path), ["Old/café.dst"]);
  assert.equal((await s.call("GET", "/api/sticks")).json[0].ownFiles.count, 1);
});

test("a wrong list of own files is refused", async () => {
  const s = await startServer();
  const { stick, pairCode } = (await s.call("POST", "/api/sticks", { name: "One" })).json;
  const { token } = (await s.call("POST", "/api/device/pair", { ...(await startPairing(pairCode)).request })).json;
  const send = async (text: string, auth = token) =>
    (await fetch(`${s.url}/api/device/own-files`, {
      method: "POST",
      headers: { authorization: `Bearer ${auth}`, "content-type": "application/x-ndjson" },
      body: text,
    })).status;
  const line = '{"path":"a.pes","size":1}\n';
  assert.equal(await send(`${line}{"files":1,"more":4}\n`), 204);
  for (const text of ["", "nonsense", "null", line, `${line}{"files":2}`, '{"path":"a","size":-1}\n{"files":1}', '{"size":1}\n{"files":1}']) {
    assert.equal(await send(text), 400, text);
  }
  assert.equal(await send('{"files":0}', "wrong"), 401);
  assert.deepEqual((await s.call("GET", `/api/sticks/${stick.id}/own-files`)).json, {
    files: [{ path: "a.pes", size: 1, blocks: false }],
    count: 5,
  });
  assert.equal(await send('{"files":0,"more":0}\n'), 204);
  assert.equal((await s.call("GET", `/api/sticks/${stick.id}/own-files`)).json.count, 0);
});

test("leave files and folders out of the mirror", async () => {
  const s = await startServer();
  const a = await s.folder("a");
  const inner = await s.folder("inner", a);
  const one = (await s.upload("one.pes", "one", a)).json;
  await s.upload("two.pes", "two", inner);
  await s.upload("loose.pes", "loose");
  const { id, sim } = await s.pairedStick("One");
  await s.call("PATCH", `/api/sticks/${id}`, { mirror: true });
  const synced = async () => {
    await sim.sync();
    return drive(sim);
  };

  await s.call("DELETE", `/api/sticks/${id}/folders/${inner}`);
  await s.call("DELETE", `/api/sticks/${id}/files/${one.id}`);
  assert.deepEqual(await synced(), ["loose.pes"]);
  await s.upload("three.pes", "three", a);
  await s.upload("four.pes", "four", inner);
  assert.deepEqual(await synced(), ["a/three.pes", "loose.pes"], "new files are mirrored, but not in a folder that is left out");
  const left = (await s.call("DELETE", `/api/sticks/${id}/root`)).json;
  assert.deepEqual(left.leftOut, { root: true, folderIds: [inner], fileIds: [one.id] });
  assert.deepEqual([left.root, left.folderIds, left.fileIds], [false, [], []], "the normal choice stays the same");
  await s.call("PUT", `/api/sticks/${id}/folders/${inner}`);
  assert.deepEqual(await synced(), ["a/inner/four.pes", "a/inner/two.pes", "a/three.pes"]);
  await s.call("PUT", `/api/sticks/${id}/left-out`, { root: false, folderIds: [a], fileIds: [] });
  assert.deepEqual(await synced(), ["loose.pes"]);
  assert.equal((await s.call("PATCH", `/api/sticks/${id}`, { mirror: false })).json.fileCount, 0);
});

test("send a part of a file, and only let the browser open safe types", async () => {
  const s = await startServer();
  const ids: Record<string, number> = {};
  for (const name of ["song.mp3", "page.html", "drawing.svg", "guide.pdf", "empty.txt"]) {
    ids[name] = (await s.upload(name, name === "empty.txt" ? "" : "0123456789")).json.id;
  }
  const get = (name: string, range?: string, view = "?view") =>
    s.call("GET", `/api/files/${ids[name]}/content${view}`, undefined, range ? { range } : {});
  const part = async (range: string) => {
    const { status, text, headers } = await get("song.mp3", range);
    return [status, text, headers.get("content-range")];
  };
  assert.deepEqual(await part("bytes=2-4"), [206, "234", "bytes 2-4/10"]);
  assert.deepEqual(await part("bytes=7-"), [206, "789", "bytes 7-9/10"]);
  assert.deepEqual(await part("bytes=-2"), [206, "89", "bytes 8-9/10"]);
  assert.deepEqual(await part("bytes=5-99"), [206, "56789", "bytes 5-9/10"]);
  assert.equal((await part("bytes=10-"))[0], 416);
  assert.equal((await get("empty.txt")).status, 200);

  const song = (await get("song.mp3")).headers;
  assert.equal(song.get("content-type"), "audio/mpeg");
  assert.match(song.get("content-disposition")!, /^inline/);
  assert.match((await get("guide.pdf")).headers.get("content-security-policy")!, /default-src 'none'.*frame-ancestors 'self'/);
  assert.match((await get("drawing.svg")).headers.get("content-security-policy")!, /default-src 'none'/, "no scripts");
  const page = (await get("page.html")).headers;
  assert.equal(page.get("content-type"), "text/html");
  assert.match(page.get("content-security-policy")!, /^sandbox; default-src 'none'/, "no scripts, and no access to the dashboard");
  for (const headers of [(await get("page.html", undefined, "")).headers, (await get("song.mp3", undefined, "")).headers]) {
    assert.equal(headers.get("content-type"), "application/octet-stream");
    assert.match(headers.get("content-disposition")!, /^attachment/);
    assert.match(headers.get("content-security-policy")!, /frame-ancestors 'none'/);
  }
});

test("edit a file", async () => {
  const s = await startServer();
  const { id, sha256: old } = (await s.upload("notes.txt", "one")).json;
  const save = (text: string, sha256: string, headers = {}) => s.call("PUT", `/api/files/${id}/content?old=${sha256}`, Buffer.from(text), headers);
  const contents = async () => (await s.call("GET", `/api/files/${id}/content`)).text;
  assert.equal((await save("two", old, { cookie: "" })).status, 401);
  const { json: file } = await save("two", old);
  assert.deepEqual([file.id, file.name, file.size, await contents()], [id, "notes.txt", 3, "two"]);
  assert.equal((await save("three", old)).status, 409, "somebody else changed it");
  assert.equal(await contents(), "two");
  assert.equal((await save("", file.sha256)).status, 200);
  assert.equal(await contents(), "");
});

test("show the storage space of the server", async () => {
  const s = await startServer();
  await s.upload("a.txt", "12345");
  const copy = (await s.upload("b.txt", "12345")).json.id;
  await s.upload("c.txt", "123");
  await s.call("DELETE", `/api/files/${copy}`);
  const { storage, trashCount } = (await s.call("GET", "/api/library")).json;
  assert.equal(storage.fileBytes, 8, "the same contents count once");
  assert.ok(storage.totalBytes > storage.freeBytes && storage.freeBytes > 0);
  assert.equal(trashCount, 1);
});

test("show the progress of a sync", async () => {
  const s = await startServer();
  await s.upload("a.pes", "a".repeat(1000));
  await s.upload("b.pes", "b".repeat(500));
  const { stick, pairCode } = (await s.call("POST", "/api/sticks", { name: "One" })).json;
  await s.call("PATCH", `/api/sticks/${stick.id}`, { mirror: true });
  const { token } = (await s.call("POST", "/api/device/pair", { ...(await startPairing(pairCode)).request })).json;
  const device = (path: string, body?: unknown, headers = {}) =>
    fetch(`${s.url}/api/device/${path}`, {
      method: body ? "POST" : "GET",
      headers: { authorization: `Bearer ${token}`, ...(body ? { "content-type": "application/json" } : {}), ...headers },
      body: body ? JSON.stringify(body) : undefined,
    });
  const progress = async () => (await s.call("GET", "/api/sticks")).json[0].progress;
  // The server counts a file as done just after the last byte is sent, so wait for it.
  const progressAfter = async (filesDone: number) => {
    for (let i = 0; i < 100 && (await progress())?.filesDone !== filesDone; i++) await new Promise((done) => setTimeout(done, 10));
    return progress();
  };
  assert.equal(await progress(), null);
  const [, a, b] = (await (await device("manifest")).text()).trim().split("\n").map((line) => JSON.parse(line));

  const { updatedAt } = (await s.call("GET", "/api/library")).json.files.find((file: { name: string }) => file.name === "a.pes");
  assert.equal(a.changed, Math.floor(updatedAt / 1000));

  assert.equal((await device("progress", { files: 2, bytes: 1500, totalBytes: 5000, freeBytes: 5000 })).status, 204);
  assert.deepEqual(await progress(), { files: 2, bytes: 1500, filesDone: 0, bytesDone: 0, path: null });
  await (await device(`files/${a.sha256}`)).text();
  assert.deepEqual(await progressAfter(1), { files: 2, bytes: 1500, filesDone: 1, bytesDone: 1000, path: "a.pes" });
  await (await device(`files/${b.sha256}`, undefined, { range: "bytes=100-" })).text();
  assert.deepEqual(await progressAfter(2), { files: 2, bytes: 1500, filesDone: 2, bytesDone: 1500, path: "b.pes" });
  await (await device(`files/${a.sha256}`)).text();
  assert.equal((await progress()).bytesDone, 1500, "a second download of the same file isn't counted twice");
  await device("status", { revision: null, error: "Full" });
  assert.equal(await progress(), null);

  // The storage space is known before the sync is done.
  await device("progress", { files: 1, bytes: 1000, totalBytes: 5000, freeBytes: 4000 });
  const [{ totalBytes, freeBytes }] = (await s.call("GET", "/api/sticks")).json;
  assert.deepEqual([totalBytes, freeBytes], [5000, 4000]);
  assert.equal((await device("progress", { files: 1, bytes: 1000 })).status, 400);
  await device("status", { revision: null, error: "Full" });

  // The stick can fail to send the totals.
  await (await device(`files/${a.sha256}`)).text();
  assert.deepEqual(await progressAfter(1), { files: null, bytes: null, filesDone: 1, bytesDone: 1000, path: "a.pes" });
});

const put = (sim: SimStick, path: string, text: string) => {
  mkdirSync(join(sim.drive, path, ".."), { recursive: true });
  writeFileSync(join(sim.drive, path), text);
};

/** Wait until a copy is ready or failed. */
async function copyDone(s: Awaited<ReturnType<typeof startServer>>, id: string) {
  for (let i = 0; i < 100; i++) {
    const { json } = await s.call("GET", `/api/copies/${id}`);
    if (json.ready || json.error) return json;
    await new Promise((done) => setTimeout(done, 10));
  }
  throw new Error("The copy takes too long");
}

test("show a file that is only on a stick, and put it in the library", async () => {
  const s = await startServer({ maxUploadBytes: 1000 });
  const { id, sim } = await s.pairedStick("One");
  put(sim, "Flowers/old.txt", "from the stick");
  put(sim, "big.txt", "x".repeat(1001));
  await sim.sync();
  const start = (path: string) => s.call("POST", `/api/sticks/${id}/copies`, { path });
  assert.match((await start("Flowers/old.txt")).json.error, /didn't send its settings/);
  await sim.sendSettings();
  assert.equal((await start("Flowers/other.txt")).status, 404);
  assert.equal((await start("big.txt")).status, 413);

  const waiting = sim.doTasks(20);
  const copy = (await start("Flowers/old.txt")).json;
  assert.deepEqual([copy.size, copy.ready], [14, false]);
  assert.equal(await waiting, 1, "the stick gets the task while it is waiting");
  assert.equal((await copyDone(s, copy.id)).ready, true);
  const shown = await s.call("GET", `/api/copies/${copy.id}/content`);
  assert.equal(shown.text, "from the stick");

  assert.equal((await s.call("POST", `/api/copies/${copy.id}/library`, {})).status, 201);
  assert.equal((await s.call("POST", `/api/copies/${copy.id}/library`, {})).status, 201, "a second time changes nothing");
  const { folders, files } = (await s.call("GET", "/api/library")).json;
  assert.deepEqual(folders.map((folder: { name: string }) => folder.name), ["Flowers"]);
  assert.deepEqual(files.map((file: { name: string }) => file.name), ["old.txt"]);
  assert.deepEqual(await sim.sync(), { added: [], removed: [] }, "the stick already has it");
  assert.equal((await s.call("GET", `/api/sticks/${id}/own-files`)).json.count, 1);
  assert.equal((await s.call("GET", "/api/sticks")).json[0].upToDate, true);

  await s.call("DELETE", `/api/copies/${copy.id}`);
  assert.equal((await s.call("GET", `/api/copies/${copy.id}`)).status, 404);
  assert.deepEqual(readdirSync(join(s.dataDir, "incoming")), []);
});

test("a file that is gone from the stick gives an error", async () => {
  const s = await startServer();
  const { id, sim } = await s.pairedStick("One");
  put(sim, "old.txt", "old");
  await sim.sync();
  await sim.sendSettings();
  rmSync(join(sim.drive, "old.txt"));
  const copy = (await s.call("POST", `/api/sticks/${id}/copies`, { path: "old.txt" })).json;
  assert.equal((await s.call("GET", `/api/copies/${copy.id}/content`)).status, 409);
  await sim.doTasks(0);
  assert.match((await copyDone(s, copy.id)).error, /isn't on the stick anymore/);
});

test("a stick puts its own files on the server", async () => {
  const s = await startServer();
  const { id, sim } = await s.pairedStick("One");
  put(sim, "Flowers/Red/rose.pes", "rose");
  assert.equal((await sim.putOnServer("Flowers/Red/rose.pes")).status, 204);
  assert.deepEqual(await sim.sync(), { added: [], removed: [] });

  await s.upload("a.txt", "from the server");
  put(sim, "A.txt", "from the stick");
  const refused = await sim.putOnServer("A.txt");
  assert.equal(refused.status, 409);
  assert.equal(((await refused.json()) as { canReplace: boolean }).canReplace, true);
  assert.equal((await sim.putOnServer("A.txt", true)).status, 204);
  assert.equal((await s.call("GET", "/api/library")).json.files.length, 2);

  put(sim, "netstick.dat", "x");
  assert.equal((await sim.putOnServer("netstick.dat")).status, 400);

  // Files outside the folder of the stick go to the library, but would get another place on the stick.
  await s.call("PATCH", `/api/sticks/${id}`, { basePath: "EMB" });
  put(sim, "EMB/in.txt", "in");
  put(sim, "out.txt", "out");
  assert.equal((await sim.putOnServer("EMB/in.txt")).status, 204);
  assert.equal((await sim.putOnServer("out.txt")).status, 204);
  const { folders, files } = (await s.call("GET", "/api/library")).json;
  assert.deepEqual(folders.map((folder: { name: string }) => folder.name), ["Flowers", "Red"]);
  const idOf = (name: string) => files.find((file: { name: string }) => file.name === name).id;
  const { fileIds } = (await s.call("GET", "/api/sticks")).json[0];
  assert.ok(fileIds.includes(idOf("in.txt")) && !fileIds.includes(idOf("out.txt")));
});

test("a file from a mirroring stick isn't left out anymore", async () => {
  const s = await startServer();
  const { id, sim } = await s.pairedStick("One");
  const flowers = await s.folder("Flowers");
  const other = (await s.upload("other.txt", "other", flowers)).json;
  await s.call("PATCH", `/api/sticks/${id}`, { mirror: true });
  await s.call("PUT", `/api/sticks/${id}/left-out`, { root: false, folderIds: [flowers], fileIds: [] });
  put(sim, "Flowers/own.txt", "own");
  assert.equal((await sim.putOnServer("Flowers/own.txt")).status, 204);
  const [stick] = (await s.call("GET", "/api/sticks")).json;
  assert.deepEqual(stick.leftOut, { root: false, folderIds: [], fileIds: [other.id] });
  await sim.sync();
  assert.deepEqual(drive(sim), ["Flowers/own.txt"]);
});

test("change the settings of a stick", async () => {
  const s = await startServer();
  const { id, sim } = await s.pairedStick("One");
  const change = (settings: object) => s.call("PATCH", `/api/sticks/${id}/device`, settings);
  assert.equal((await change({ hostname: "attic" })).status, 409, "before the stick sent its settings");
  await sim.sendSettings();
  const screen = { turn: 90, seconds: 10, hidden: ["wifi"] };
  for (const wrong of [{ hostname: "a b" }, { hostname: "-a" }, { hostname: "a".repeat(33) }, { screen: { ...screen, turn: 45 } }, { screen: {} }]) {
    assert.equal((await change(wrong)).status, 400, JSON.stringify(wrong));
  }

  const work = sim.doTasks(20);
  const { status, json } = await change({ hostname: "Attic", screen, updateBoard: "simulator" });
  assert.equal(status, 200);
  assert.deepEqual(json.device, { name: "One", hostname: "attic", ip: "127.0.0.1", screen, updateBoard: "simulator" });
  assert.equal(await work, 1);
  assert.deepEqual(sim.settings, { name: "One", hostname: "attic", screen });
});

test("send a new name to the stick", async () => {
  const s = await startServer();
  const { id, sim } = await s.pairedStick("One");
  await s.call("PATCH", `/api/sticks/${id}`, { name: "Two" });
  assert.equal(await sim.doTasks(0), 0, "before the stick sent its settings");
  await sim.sendSettings();
  assert.equal(await sim.doTasks(0), 1);
  assert.equal(sim.settings.name, "Two");
  assert.equal(await sim.doTasks(0), 0, "only once");

  const work = sim.doTasks(20);
  await s.call("PATCH", `/api/sticks/${id}`, { name: "Three" });
  assert.equal(await work, 1);
  assert.equal(sim.settings.name, "Three");
});

test("a waiting stick syncs soon after a change", async () => {
  const s = await startServer();
  const { id, sim } = await s.pairedStick("One");
  await sim.sync();
  await s.call("PATCH", `/api/sticks/${id}`, { mirror: true });
  const start = Date.now();
  const work = sim.doTasks(20);
  await s.upload("a.txt", "a");
  assert.equal(await work, 0);
  const seconds = (Date.now() - start) / 1000;
  assert.ok(seconds > 2.5 && seconds < 10, `${seconds} seconds`);
  assert.deepEqual((await sim.sync())!.added, ["a.txt"]);

  const removed = sim.doTasks(20);
  await s.call("DELETE", `/api/sticks/${id}`);
  await assert.rejects(removed, /401/);
});

test("compare versions", () => {
  assert.ok(isNewer("0.10.0", "0.9.9"));
  assert.ok(isNewer("1.0.0", "0.9.9"));
  assert.ok(!isNewer("0.9.0", "0.9.0"));
  assert.ok(!isNewer("0.8.9", "0.9.0"));
  assert.ok(!isNewer("0.9.0", "simulator"));
});

/** Start a server that knows new firmware, with one stick that is online. */
async function startWithFirmware() {
  const releases = await startReleases({ "0.1.0": "- Old", "0.3.0": "- Third", "0.2.0": "- Second" });
  cleanups.push(releases.close);
  const s = await startServer({ firmwareUrl: releases.url });
  const addStick = async (board: string) => {
    const { json } = await s.call("POST", "/api/sticks", { name: board });
    const sim = new SimStick(s.url, tempDir(), undefined, board, releases.url);
    await sim.pair(json.pairCode);
    await sim.sendSettings();
    await sim.sync();
    return { id: json.stick.id as number, sim };
  };
  const { id, sim } = await addStick("t_dongle_s3");
  const stick = async () => (await s.call("GET", "/api/sticks")).json.find((other: { id: number }) => other.id === id);
  while (!(await stick()).newFirmware) await new Promise((resolve) => setTimeout(resolve, 10));
  return { ...s, releases, id, sim, stick, addStick, url: `/api/sticks/${id}/firmware` };
}

test("update the firmware of a stick", async () => {
  const s = await startWithFirmware();
  const { version, notes } = (await s.stick()).newFirmware;
  assert.equal(version, "0.3.0");
  assert.deepEqual(notes, [{ version: "0.3.0", text: "- Third" }, { version: "0.2.0", text: "- Second" }]);

  assert.equal((await s.call("POST", s.url)).status, 204);
  assert.equal((await s.call("POST", s.url)).status, 409, "already updating");
  assert.equal((await s.stick()).firmwareUpdate.state, "copying");
  assert.equal(await s.sim.doTasks(0), 1);
  const { state, bytesDone, size } = (await s.stick()).firmwareUpdate;
  assert.deepEqual({ state, size }, { state: "waiting", size: 300_000 });
  assert.ok(bytesDone > 0, "the stick sent its progress");
  assert.equal(await s.sim.doTasks(0), 0, "the task is done");
  assert.ok(await s.sim.installFirmware());
  const done = await s.stick();
  assert.deepEqual([done.firmware, done.firmwareUpdate, done.newFirmware], ["0.3.0", null, null]);
  assert.equal((await s.call("POST", s.url)).status, 409, "nothing newer");
});

test("a stick sends the progress of its own firmware download", async () => {
  const s = await startWithFirmware();
  await s.sim.disconnect();
  const { pairCode } = (await s.call("POST", `/api/sticks/${s.id}/pair-code`)).json;
  const { token } = (await s.call("POST", "/api/device/pair", { ...(await startPairing(pairCode)).request, board: "T-Dongle-S3", firmware: "0.1.0" })).json;
  const headers = { authorization: `Bearer ${token}` };
  const firmware = { board: "t_dongle_s3", version: "0.1.0" };
  await s.call("POST", "/api/device/settings", { name: "t_dongle_s3", ip: "10.0.0.5", hostname: "a", firmware }, headers);
  await s.call("POST", s.url);
  const { tasks } = (await s.call("GET", "/api/device/tasks", undefined, headers)).json;
  const send = async (bytesDone: unknown) => (await s.call("POST", `/api/device/tasks/${tasks[0].id}/progress`, { bytesDone }, headers)).status;
  assert.equal(await send(120_000), 204);
  assert.equal((await s.stick()).firmwareUpdate.bytesDone, 120_000);
  assert.equal(await send(300_001), 400);
  assert.equal(await send("all"), 400);
  await s.call("DELETE", s.url);
  assert.equal(await send(200_000), 404, "somebody cancelled the update");
});

test("cancel a firmware update, and show what went wrong", async () => {
  const s = await startWithFirmware();
  await s.call("POST", s.url);
  await s.sim.doTasks(0);
  assert.equal((await s.call("DELETE", s.url)).status, 204);
  assert.equal(await s.sim.installFirmware(), false);
  assert.equal((await s.stick()).firmware, "0.1.0");

  await s.call("POST", s.url);
  await s.sim.doTasks(0);
  await s.sim.installFirmware("The new firmware can't connect to the Wi-Fi.");
  const { state, error } = (await s.stick()).firmwareUpdate;
  assert.deepEqual({ state, error }, { state: "failed", error: "The new firmware can't connect to the Wi-Fi." });
  assert.equal(await s.sim.doTasks(0), 0, "a stick doesn't try again by itself");

  assert.equal((await s.call("POST", s.url)).status, 204, "try again");
  await s.sim.doTasks(0);
  assert.ok(await s.sim.installFirmware());
  assert.equal((await s.stick()).firmwareUpdate, null);
});

test("a stick that can't reach GitHub doesn't update", async () => {
  const s = await startWithFirmware();
  s.releases.setDown(true);
  assert.equal((await s.call("POST", s.url)).status, 204);
  await s.sim.doTasks(0);
  const { state, error } = (await s.stick()).firmwareUpdate;
  assert.deepEqual({ state, error }, { state: "failed", error: "The stick can't reach GitHub." });

  // Another board has no firmware in this release.
  s.releases.setDown(false);
  const other = await s.addStick("s3_zero");
  const { json } = await s.call("GET", "/api/sticks");
  assert.equal(json.find((stick: { id: number }) => stick.id === other.id).newFirmware, null);
  assert.equal((await s.call("POST", `/api/sticks/${other.id}/firmware`)).status, 409);
});

test("download the newest firmware for the cable", async () => {
  const s = await startWithFirmware();
  const { cable, notes } = (await s.call("GET", "/api/firmware")).json;
  assert.equal(cable.version, "0.3.0");
  assert.deepEqual(notes.map((note: { version: string }) => note.version), ["0.3.0", "0.2.0", "0.1.0"]);
  assert.deepEqual(cable.files.map((file: { board: string }) => file.board), ["t_dongle_s3", "generic_8mb"]);
  assert.equal((await s.call("GET", "/api/firmware/t_dongle_s3")).text, s.releases.firmwareOf("0.3.0").toString());
  assert.equal((await s.call("GET", "/api/firmware/s3_zero")).status, 404);
  assert.equal((await s.call("GET", "/api/firmware/t_dongle_s3", undefined, { cookie: "" })).status, 401);
  s.releases.setDown(true);
  assert.equal((await s.call("GET", "/api/firmware/t_dongle_s3")).status, 502);

  const without = await startServer();
  const { httpsAddress, ...rest } = (await without.call("GET", "/api/firmware")).json;
  assert.deepEqual(rest, { cable: null, notes: [], httpsPort: 7843 });
  assert.match(httpsAddress ?? "https://1.1.1.1:7843", /^https:\/\/[\d.]+:7843$/); // null without a network
});

test("use the dashboard over https", async () => {
  const dataDir = join(tempDir(), "new"); // the server makes this folder
  const certificate = await getCertificate(dataDir);
  assert.deepEqual(await getCertificate(dataDir), certificate);
  assert.equal(statSync(join(dataDir, "https.pem")).mode & 0o777, 0o600);

  let code = "";
  const app = await buildApp(
    { port: 0, publicPort: 8090, httpsPort: 7843, publicHttpsPort: 9443, host: "127.0.0.1", dataDir, maxUploadBytes: 1 << 20, trustProxyHops: 1, pollSeconds: 30, firmwareUrl: "" },
    { announceSetupCode: (value) => (code = value ?? code), certificate: certificate.cert },
  );
  cleanups.push(() => app.close());
  const httpUrl = await app.listen({ port: 0, host: "127.0.0.1" });
  const server = await startHttps(app, certificate, 0, "127.0.0.1");
  cleanups.push(() => void server.close());

  await fetch(`${httpUrl}/api/session`);
  const setCookie = await new Promise<string>((resolve, reject) => {
    const { port } = server.address() as AddressInfo;
    // The certificate has no name of a server in it, so only check that it is ours.
    const options = { port, path: "/api/setup", method: "POST", agent: false, ca: certificate.cert, checkServerIdentity: () => undefined };
    const sent = httpsRequest(options, (response) => {
      response.resume();
      resolve(String(response.headers["set-cookie"]));
    });
    sent.on("error", reject);
    sent.setHeader("X-NetStick", "1").setHeader("Content-Type", "application/json");
    sent.end(JSON.stringify({ code, password: PASSWORD }));
  });
  // The http address uses the same cookie, so it can't be "secure".
  assert.match(setCookie, /netstick_session=/);
  assert.doesNotMatch(setCookie, /Secure/);
  // The dashboard gets both ports, on both addresses.
  const cookie = setCookie.split(";")[0]!;
  const overHttps = await new Promise<string>((resolve, reject) => {
    const { port } = server.address() as AddressInfo;
    const options = { port, path: "/api/library", agent: false, ca: certificate.cert, checkServerIdentity: () => undefined, headers: { cookie } };
    httpsRequest(options, (response) => void text(response).then(resolve, reject)).on("error", reject).end();
  });
  assert.deepEqual(JSON.parse(overHttps).ports, { http: 8090, https: 9443 });
  const overHttp = await fetch(`${httpUrl}/api/library`, { headers: { cookie } });
  assert.deepEqual(((await overHttp.json()) as { ports: unknown }).ports, { http: 8090, https: 9443 });
  const overProxy = await fetch(`${httpUrl}/api/library`, { headers: { cookie, "x-forwarded-for": "10.0.0.9" } });
  assert.equal(((await overProxy.json()) as { ports: unknown }).ports, null);

  // A stick gets the certificate, but never the private key.
  const forStick = await (await fetch(`${httpUrl}/api/device/certificate`)).json();
  assert.deepEqual(forStick, { certificate: certificate.cert });
  assert.match(certificate.cert, /^-----BEGIN CERTIFICATE-----/);
  assert.doesNotMatch(certificate.cert, /PRIVATE/);
  const behindProxy = await fetch(`${httpUrl}/api/device/certificate`, { headers: { "x-forwarded-for": "10.0.0.1" } });
  assert.equal(behindProxy.status, 404);

  // With https, a stick only pairs if the certificate that it got is the one of this server.
  const headers = { cookie, "x-netstick": "1", "content-type": "application/json" };
  const made = await fetch(`${httpUrl}/api/sticks`, { method: "POST", headers, body: JSON.stringify({ name: "One" }) });
  const { stick, pairCode } = (await made.json()) as { stick: { id: number }; pairCode: string };
  assert.match(pairCode, /^\w{4}-\w{4}-\w{4}$/);
  const post = (path: string, body: unknown) => fetch(`${httpUrl}${path}`, { method: "POST", headers, body: JSON.stringify(body) });
  const pair = async (seen: string, newCode = pairCode, more = {}, overHttps = true) => {
    const pairing = await startPairing(newCode, seen);
    assert.doesNotMatch(JSON.stringify(pairing.request), new RegExp(newCode));
    const options = { port: overHttps ? (server.address() as AddressInfo).port : new URL(httpUrl).port, path: "/api/device/pair", method: "POST", agent: false, headers: { "content-type": "application/json", ...more } };
    const answer = await new Promise<{ status: number; text: string }>((resolve, reject) => {
      const use = async (response: IncomingMessage) => resolve({ status: response.statusCode!, text: (await response.toArray()).join("") });
      const sent = overHttps ? httpsRequest({ ...options, ca: certificate.cert, checkServerIdentity: () => undefined }, use) : request(options, use);
      sent.on("error", reject).end(JSON.stringify(pairing.request));
    });
    return { status: answer.status, isServer: answer.status === 200 && pairing.isServer(JSON.parse(answer.text) as { token: string; proof: string }) };
  };
  const other = await getCertificate(join(tempDir(), "other"));
  assert.equal((await pair(other.cert)).status, 403, "somebody in between has another certificate");
  assert.equal((await pair(certificate.cert + other.cert)).status, 403);
  assert.equal((await pair("")).status, 403, "the certificate must be in the proof");
  assert.equal((await pair(certificate.cert, pairCode, {}, false)).status, 403, "somebody in between can't pass it on over http");
  assert.deepEqual(await pair(certificate.cert), { status: 200, isServer: true });
  const again = await fetch(`${httpUrl}/api/sticks/${stick.id}/pair-code`, { method: "POST", headers, body: "{}" });
  const next = ((await again.json()) as { pairCode: string }).pairCode;
  assert.deepEqual(await pair("", next, { "x-forwarded-for": "10.0.0.1" }), { status: 200, isServer: true }, "a reverse proxy has its own certificate");
  const third = ((await (await post(`/api/sticks/${stick.id}/pair-code`, {})).json()) as { pairCode: string }).pairCode;
  assert.deepEqual(await pair("", third, {}, false), { status: 200, isServer: true }, "a stick can also use http");

  // The dashboard puts a code that stays valid on a new stick, with the certificate of this server.
  const flashed = async (server: string) => (await (await post(`/api/sticks/${stick.id}/flash`, { server })).json()) as { certificate: string; code: string };
  assert.equal((await flashed("https://sticks.example.com")).certificate, "", "a reverse proxy has its own certificate");
  const forFlash = await flashed("https://192.168.1.10:9443/");
  assert.deepEqual(forFlash, { server: "https://192.168.1.10:9443", certificate: certificate.cert, code: forFlash.code, name: "One" });
  assert.match(forFlash.code, /^\w{24}$/);
  assert.deepEqual(await pair(certificate.cert, forFlash.code), { status: 200, isServer: true });
  assert.equal((await pair(certificate.cert, forFlash.code)).status, 403, "the code only works once");
  for (const server of ["http://192.168.1.10:7842", "https://localhost:9443", "192.168.1.10", "https://a.nl/x", 5]) {
    assert.equal((await post(`/api/sticks/${stick.id}/flash`, { server })).status, 400);
  }

  const session = await fetch(`${httpUrl}/api/session`, { headers: { cookie } });
  assert.equal(((await session.json()) as { signedIn: boolean }).signedIn, true);

  const login = await fetch(`${httpUrl}/api/login`, {
    method: "POST",
    headers: { "x-netstick": "1", "content-type": "application/json", "x-forwarded-proto": "https" },
    body: JSON.stringify({ password: PASSWORD }),
  });
  assert.match(login.headers.get("set-cookie")!, /Secure/);
});

test("find new firmware while the dashboard is open", async (t) => {
  const versions: Record<string, string> = { "0.1.0": "- First" };
  const releases = await startReleases(versions);
  cleanups.push(releases.close);
  const s = await startServer({ firmwareUrl: releases.url });
  const newest = async () => (await s.call("GET", "/api/firmware")).json.cable?.version;
  const waitFor = async (version: string) => {
    for (let i = 0; i < 100 && (await newest()) !== version; i++) await new Promise((resolve) => setTimeout(resolve, 10));
    assert.equal(await newest(), version);
  };
  await waitFor("0.1.0");

  versions["0.2.0"] = "- Second";
  await s.call("GET", "/api/sticks");
  await new Promise((resolve) => setTimeout(resolve, 50));
  assert.equal(await newest(), "0.1.0", "not too often");
  t.mock.timers.enable({ apis: ["Date"], now: Date.now() + 2 * 60 * 1000 });
  await s.call("GET", "/api/sticks");
  await waitFor("0.2.0");
});

test("download the mock stick and run it", async () => {
  await import("../tools/mock-stick/build.ts");
  const s = await startServer();
  const { status, headers, text } = await s.call("GET", "/api/mock-stick");
  assert.equal(status, 200);
  assert.match(headers.get("content-disposition")!, /attachment; filename="mock-stick.mjs"/);

  const dir = tempDir();
  writeFileSync(join(dir, "mock-stick.mjs"), text);
  const { json } = await s.call("POST", "/api/sticks", { name: "Mock" });
  const { stdout } = await promisify(execFile)(process.execPath, ["mock-stick.mjs", s.url, "files", json.pairCode, "--once"], { cwd: dir });
  assert.match(stdout, /Paired as "Mock"/);
});

/** Start the page of a mock stick, with a function to use it. */
async function startPage(sim: SimStick) {
  const page = new StickPage(sim, loadAssets());
  const url = await page.start();
  cleanups.push(() => page.stop());
  let key = "";
  async function call(method: string, path: string, body?: unknown, headers: Record<string, string> = {}) {
    const response = await fetch(url + path, {
      method,
      headers: { ...(key && { authorization: `Bearer ${key}` }), "content-type": "application/json", ...headers },
      body: Buffer.isBuffer(body) ? new Uint8Array(body) : method === "GET" ? undefined : JSON.stringify(body ?? {}),
    });
    const data = Buffer.from(await response.arrayBuffer());
    const isJson = response.headers.get("content-type") === "application/json";
    return { status: response.status, data, json: isJson ? JSON.parse(data.toString()) : null };
  }
  const getAccess = async (code?: string) => (key = (await call("POST", "/api/access", { code })).json.key);
  return { url, call, getAccess };
}

test("use the page of a mock stick", async () => {
  const s = await startServer();
  const folder = await s.folder("Flowers");
  await s.upload("rose.pes", "rose", folder);
  const { id, sim } = await s.pairedStick("One");
  await s.call("PUT", `/api/sticks/${id}/folders/${folder}`);
  await sim.sync();
  const page = await startPage(sim);
  await sim.sendSettings();
  assert.equal((await s.call("GET", "/api/sticks")).json[0].device.port, sim.port);

  assert.match((await page.call("GET", "/")).data.toString(), /<title>NetStick/);
  assert.ok((await page.call("GET", "/restart.js")).data.toString().includes(`http://127.0.0.1:${sim.port}/?restarted`), "the link after a restart works");
  assert.equal((await page.call("GET", "/api/files")).status, 401);
  assert.equal((await page.call("POST", "/api/access")).status, 403);
  await page.call("POST", "/mock/button", { held: 100, released: true });
  assert.ok(await page.getAccess());
  assert.equal((await page.call("POST", "/api/access")).status, 403, "every press is for one browser");

  const name = encodeURIComponent("Own/tulip.pes");
  assert.equal((await page.call("PUT", `/api/file?path=${name}`, Buffer.from("tulip"))).status, 200);
  assert.equal((await page.call("PUT", `/api/file?path=${name}`, Buffer.from("tulip"))).status, 409);
  assert.equal((await page.call("GET", `/api/file?path=${name}`)).data.toString(), "tulip");
  assert.equal((await page.call("GET", `/api/file?path=${encodeURIComponent("../state.json")}`)).status, 400);
  assert.equal((await page.call("POST", "/api/delete", { path: "Flowers" })).status, 409, "this comes from the server");
  assert.equal((await page.call("POST", "/api/move", { from: "Own/tulip.pes", to: "tulip.pes" })).status, 200);
  const rose = (await page.call("GET", "/api/files")).data.toString().split("\n").find((line) => line.includes("rose.pes"))!;
  const { updatedAt } = (await s.call("GET", "/api/library")).json.files[0];
  assert.equal(JSON.parse(rose).changed, Math.floor(updatedAt / 1000), "a synced file has the date of the server");
  const lines = (await page.call("GET", "/api/files")).data.toString().trim().split("\n").map((line) => JSON.parse(line));
  assert.deepEqual(lines.map(({ path, own }) => [path, own]), [["Flowers", undefined], ["Flowers/rose.pes", false], ["Own", undefined], ["tulip.pes", true], [undefined, undefined]]);

  await page.call("POST", "/api/send", { path: "tulip.pes" });
  while ((await page.call("GET", "/api/status")).json.send.state === "sending") await new Promise((resolve) => setTimeout(resolve, 10));
  assert.equal((await page.call("GET", "/api/status")).json.send.state, "done");

  await page.call("POST", "/mock/button", { held: 5000, released: false });
  assert.equal(sim.paired, false);
  assert.ok(existsSync(join(sim.drive, "tulip.pes")), "the files are kept");
  assert.equal((await page.call("GET", "/api/files")).status, 401, "a reset makes a new key");
});

test("use a mock stick without a server", async () => {
  const s = await startServer();
  const folder = await s.folder("Flowers");
  await s.upload("rose.pes", "rose", folder);
  const { id, sim } = await s.pairedStick("One");
  await s.call("PUT", `/api/sticks/${id}/folders/${folder}`);
  await sim.sync();
  const page = await startPage(sim);
  await page.call("POST", "/mock/button", { held: 100, released: true });
  await page.getAccess();
  const status = async () => (await page.call("GET", "/api/status")).json;
  assert.match((await page.call("GET", "/changelog.md")).data.toString(), /^## \d+\.\d+\.\d+$/m);
  assert.equal((await page.call("POST", "/api/name", { name: "Mine" })).status, 400, "the name comes from the server");

  const syncing = sim.sync();
  assert.equal((await page.call("POST", "/api/disconnect")).status, 200);
  await syncing.catch(() => {});
  const { state, server, name } = await status();
  assert.deepEqual([state, server, name], ["alone", "", "One"]);
  const stick = async () => (await s.call("GET", "/api/sticks")).json[0];
  while ((await stick()).paired) await new Promise((resolve) => setTimeout(resolve, 10));
  assert.equal((await page.call("POST", "/api/name", { name: "x".repeat(129) })).status, 400);
  assert.equal((await page.call("POST", "/api/name", { name: "Mine" })).status, 200);
  assert.equal((await status()).name, "Mine");
  assert.equal((await page.call("POST", "/api/move", { from: "Flowers/rose.pes", to: "Flowers/tulip.pes" })).status, 200, "all files belong to the user");
  await page.call("POST", "/api/move", { from: "Flowers/tulip.pes", to: "Flowers/rose.pes" });
  assert.ok(new SimStick(s.url, dirname(sim.drive)).isAlone, "also after a restart");

  const { pairCode } = (await s.call("POST", `/api/sticks/${id}/pair-code`)).json;
  const pairing = { server: s.url, code: pairCode };
  assert.equal((await fetch(`${page.url}/api/pair`, { method: "POST", headers: { "content-type": "application/json" }, body: "{}" })).status, 400, "the button was pressed");
  assert.equal((await page.call("POST", "/api/pair", pairing)).status, 200);
  assert.deepEqual(await sim.sync(), { added: [], removed: [] });
  assert.equal((await page.call("POST", "/api/delete", { path: "Flowers" })).status, 409, "the file comes from the server again");

  await sim.disconnect();
  assert.equal((await status()).mayPair, false, "others can't connect it to their server");
  const other = await fetch(`${page.url}/api/pair`, { method: "POST", headers: { "content-type": "application/json" }, body: JSON.stringify(pairing) });
  assert.equal(other.status, 403);
});

test("update the firmware from the page of a mock stick", async () => {
  const s = await startWithFirmware();
  const page = await startPage(s.sim);
  await page.call("POST", "/mock/button", { held: 100, released: true });
  await page.getAccess();
  const update = async () => (await page.call("GET", "/api/status")).json.update;
  const waitFor = async (state: string) => {
    for (let i = 0; i < 200 && (await update()).state !== state; i++) await new Promise((resolve) => setTimeout(resolve, 10));
    assert.equal((await update()).state, state);
  };
  assert.equal((await page.call("GET", "/api/firmware")).status, 404, "it didn't look yet");
  await page.call("POST", "/api/firmware/check");
  await waitFor("available");
  assert.equal((await page.call("GET", "/api/firmware")).json.notes[0].text, "- Third");
  assert.equal((await page.call("POST", "/api/firmware/update", { version: "0.2.0" })).status, 409);

  s.releases.setDown(true);
  await page.call("POST", "/api/firmware/update", { version: "0.3.0" });
  while (!(await update()).message) await new Promise((resolve) => setTimeout(resolve, 10));
  assert.match((await update()).message, /can't reach GitHub/);

  s.releases.setDown(false);
  await page.call("POST", "/api/firmware/update", { version: "0.3.0" });
  await waitFor("waiting");
  assert.equal((await s.stick()).firmwareUpdate, null, "the server has nothing to do with it");
  assert.deepEqual(await update(), { state: "waiting", version: "0.3.0", part: 0, message: "" });
  await s.sim.installFirmware();
  assert.equal((await update()).state, "none");
  assert.equal((await s.stick()).firmware, "0.3.0");

  const alone = new SimStick("", tempDir(), undefined, "t_dongle_s3", s.releases.url);
  await alone.checkFirmware();
  await alone.startUpdate();
  assert.ok(await alone.installFirmware());
  assert.deepEqual([alone.firmware, alone.firmwareState], ["0.3.0", "none"], "it also works without a server");
});

test("only this computer can use the page of a mock stick", async () => {
  const page = await startPage(new SimStick("", tempDir()));
  const status = await new Promise((resolve) =>
    request(`${page.url}/api/status`, { headers: { host: "example.com" } }, (answer) => resolve(answer.resume().statusCode)).end(),
  );
  assert.equal(status, 403);
  assert.equal((await page.call("POST", "/mock/button", {}, { "content-type": "text/plain" })).status, 400, "other websites can't press the button");
  assert.equal((await page.call("POST", "/mock/open", {}, { "content-type": "text/plain" })).status, 400);
});

test("draw the screen of a mock stick", async () => {
  const sim = new SimStick("", tempDir());
  const page = new StickPage(sim, { ...loadAssets(), screen: Buffer.from(await buildScreen()) });
  const url = await page.start();
  cleanups.push(() => page.stop());
  const answer = await fetch(`${url}/mock/screen`);
  const pixels = Buffer.from(await answer.arrayBuffer());
  assert.equal(pixels.length, 160 * 80 * 2);
  assert.ok(new Set(pixels).size > 5, "there is something on the screen");
});

test("a stick that comes back with the old firmware", async () => {
  const s = await startWithFirmware();
  const { json } = await s.call("POST", "/api/sticks", { name: "Old" });
  const { token } = (await s.call("POST", "/api/device/pair", { ...(await startPairing(json.pairCode)).request, board: "T-Dongle-S3", firmware: "0.0.9" })).json;
  const headers = { authorization: `Bearer ${token}` };
  await s.call("POST", s.url);
  const settings = { name: "Old", ip: "10.0.0.5", hostname: "a", firmware: { board: "t_dongle_s3", version: "0.0.9" } };
  assert.equal((await s.call("POST", "/api/device/settings", { ...settings, firmware: undefined }, headers)).status, 400);
  await s.call("POST", "/api/device/settings", settings, headers);
  assert.equal((await s.call("POST", `/api/sticks/${json.stick.id}/firmware`)).status, 204);
  const { tasks } = (await s.call("GET", "/api/device/tasks", undefined, headers)).json;
  assert.equal((await s.call("POST", `/api/device/tasks/${tasks[0].id}`, {}, headers)).status, 204);
  assert.equal((await s.call("POST", `/api/device/tasks/${tasks[0].id}/start`, undefined, headers)).status, 204);
  assert.equal((await s.call("DELETE", `/api/sticks/${json.stick.id}/firmware`)).status, 409, "too late to cancel");
  await s.call("POST", "/api/device/settings", settings, headers);
  const back = (await s.call("GET", "/api/sticks")).json.find((stick: { id: number }) => stick.id === json.stick.id);
  assert.equal(back.firmwareUpdate.state, "failed", "it came back with the old firmware");
});

test("open the page of a stick with a code that works once", async () => {
  const s = await startServer();
  const { id, sim } = await s.pairedStick("One");
  assert.equal((await s.call("POST", `/api/sticks/${id}/open`)).json.code, null, "before the stick sent its settings");
  await sim.sendSettings();
  const [answer] = await Promise.all([s.call("POST", `/api/sticks/${id}/open`), sim.doTasks(5)]);
  assert.match(answer.json.code, /^[0-9a-f]{32}$/);
  assert.equal(sim.useOpenCode("0".repeat(32)), null);
  assert.ok(sim.useOpenCode(answer.json.code));
  assert.equal(sim.useOpenCode(answer.json.code), null);
});

test("read the Wi-Fi networks that a computer has saved", async () => {
  const english = "\nProfiles on interface Wi-Fi:\n\nGroup policy profiles (read only)\n---------------------------------\n    <None>\n\nUser profiles\n-------------\n    All User Profile     : Home\n    All User Profile     : Café: upstairs\n";
  assert.deepEqual(namesFromNetsh(english), ["Home", "Café: upstairs"]);
  assert.deepEqual(namesFromNetsh("Profils utilisateurs\n    Profil Tous les utilisateurs    : Maison\n"), ["Maison"]);
  assert.deepEqual(namesFromNetsh("The Wireless AutoConfig Service (wlansvc) is not running.\n"), []);
  assert.deepEqual(namesFromNetworksetup("Preferred networks on en0:\n\tHome\n\tHome guests\n"), ["Home", "Home guests"]);
  assert.deepEqual(namesFromNmcli("802-3-ethernet:Wired\n802-11-wireless:Home\\: 2\n"), ["Home: 2"]);

  assert.equal(isThisComputer("127.0.0.1"), true);
  assert.equal(isThisComputer("::ffff:127.0.0.1"), true);
  assert.equal(isThisComputer("192.0.2.7"), false);

  // Without an installer, the server can be on any computer.
  const s = await startServer();
  assert.deepEqual((await s.call("GET", "/api/wifi-networks")).json, { networks: [] });
});
