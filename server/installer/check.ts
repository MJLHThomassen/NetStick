// Checks a server that an installer put on this computer. GitHub runs this after each step.
//   node installer/check.ts <address.txt> new|used|move [folder]
// "new" chooses the password and adds a folder. "used" checks that both are still there.
// "move" moves the files of the server to another folder first.
import assert from "node:assert/strict";
import { existsSync, readFileSync } from "node:fs";

const PASSWORD = "only for this test";
const [file, state, folder] = process.argv.slice(2);
if (!file || !["new", "used", "move"].includes(state ?? "")) throw new Error("Add the file with the address, and new, used or move.");

for (let tries = 0; !existsSync(file) || !readFileSync(file, "utf8").endsWith("\n"); tries++) {
  assert.ok(tries < 60, `${file} doesn't exist`);
  await new Promise((resolve) => setTimeout(resolve, 1000));
}
const address = new URL(readFileSync(file, "utf8").trim());
console.log(`The address is ${address}`);

async function call(method: string, path: string, body?: unknown, cookie = ""): Promise<Response> {
  const response = await fetch(new URL(path, address), {
    method,
    headers: { "x-netstick": "1", "content-type": "application/json", cookie },
    ...(body !== undefined && { body: JSON.stringify(body) }),
  });
  assert.ok(response.ok, `${method} ${path} answered ${response.status}: ${response.ok || (await response.text())}`);
  return response;
}

assert.match(await (await call("GET", "/")).text(), /assets/, "the dashboard is there");
const code = new URLSearchParams(address.hash.slice(1)).get("setup");
assert.equal(code !== null, state === "new", "only a new server has a setup code in the link");
const answer = state === "new" ? await call("POST", "/api/setup", { code, password: PASSWORD }) : await call("POST", "/api/login", { password: PASSWORD });
const cookie = answer.headers.getSetCookie().map((text) => text.split(";")[0]).join("; ");
if (state === "new") await call("POST", "/api/folders", { name: "Flowers", parentId: null }, cookie);
if (state === "move") {
  const settings = async (): Promise<{ path: string; problem: string | null }> => {
    const answer: any = await (await call("GET", "/api/settings", undefined, cookie)).json();
    return answer.dataFolder;
  };
  const old = (await settings()).path;
  await call("POST", "/api/settings/data-folder", { path: folder }, cookie);
  let now = await settings().catch(() => ({ path: old, problem: null as string | null }));
  for (let tries = 0; now.path === old; tries++) {
    assert.ok(tries < 60 && !now.problem, `The files didn't move. ${now.problem ?? ""}`);
    await new Promise((resolve) => setTimeout(resolve, 1000));
    now = await settings().catch(() => now); // the server is busy
  }
  console.log(`The files moved from ${old} to ${now.path}`);
}
assert.match(await (await call("GET", "/api/library", undefined, cookie)).text(), /Flowers/, "the folder is there");
console.log("NetStick works.");
