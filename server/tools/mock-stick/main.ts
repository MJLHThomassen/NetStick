// Starts a mock stick: it syncs a folder on this computer, and has the page and the screen of a real stick.
import { spawn } from "node:child_process";
import { basename } from "node:path";
import { parseArgs } from "node:util";
import { SimStick } from "../sim-stick.ts";
import { loadAssets } from "./assets.ts";
import { StickPage } from "./page.ts";

const RETRY_MS = 5000;
const TASK_SECONDS = 25;
const wait = (ms: number): Promise<void> => new Promise((resolve) => setTimeout(resolve, ms));
const messageOf = (error: unknown): string => (error instanceof Error ? error.message : String(error));

function readArguments() {
  const program = basename(process.argv[1] ?? "mock-stick.mjs");
  try {
    const { values, positionals } = parseArgs({
      allowPositionals: true,
      options: { once: { type: "boolean" }, "no-window": { type: "boolean" }, board: { type: "string" } },
    });
    const [server, folder, code] = positionals;
    if (server && folder) return { server, folder, code, once: values.once, hasWindow: !values["no-window"], board: values.board };
  } catch (error) {
    console.error(messageOf(error));
  }
  console.error(`Usage: node ${program} <server address> <folder> [pairing code] [--once] [--no-window] [--board=<board>]`);
  process.exit(2);
}

/** Try to start a program. */
function run(command: string, args: string[]): Promise<boolean> {
  return new Promise((resolve) => {
    const program = spawn(command, args, { stdio: "ignore", detached: true, windowsHide: true });
    program.on("error", () => resolve(false));
    program.on("exit", (code) => resolve(code === 0));
    program.unref();
  });
}

/** Open the window with the screen. On Windows it is a small window without an address bar. */
async function openWindow(address: string): Promise<void> {
  if (process.platform === "win32") {
    const isOpen = await run("cmd", ["/c", "start", "", "msedge", `--app=${address}`, "--window-size=460,460"]);
    if (!isOpen) await run("cmd", ["/c", "start", "", address]);
  } else {
    await run(process.platform === "darwin" ? "open" : "xdg-open", [address]);
  }
}

async function installFirmware(stick: SimStick): Promise<void> {
  console.log("New firmware is ready. It is installed in 5 seconds.");
  await wait(5000);
  console.log((await stick.installFirmware()) ? `The firmware is ${stick.firmware} now` : "The update was cancelled");
}

/**
 * Sync, and do what the server asks until it is time for the next sync.
 * @returns False if the server didn't answer
 */
async function syncAndWait(stick: SimStick): Promise<boolean> {
  let isOk = true;
  try {
    const result = await stick.sync();
    if (result) console.log(`Synced: ${result.added.length} added, ${result.removed.length} removed`);
  } catch (error) {
    console.error(`Sync failed: ${messageOf(error)}`);
    isOk = false;
  }
  try {
    while (await stick.doTasks(TASK_SECONDS)) {
      if (stick.isReadyToUpdate) await installFirmware(stick);
    }
  } catch {
    isOk = false;
  }
  return isOk;
}

const { server, folder, code, once, hasWindow, board } = readArguments();
const stick = new SimStick(server, folder, undefined, board);

if (code) {
  try {
    console.log(`Paired as "${await stick.pair(code)}"`);
  } catch (error) {
    // The stick can already be paired, if someone runs the same command again.
    if (!stick.paired || once) {
      console.error(`The stick can't pair with the server. ${messageOf(error)}`);
      process.exit(2);
    }
  }
}

if (once) {
  if (!stick.paired) {
    console.error("This stick isn't paired yet. Add the pairing code from the dashboard.");
    process.exit(2);
  }
  await stick.sendSettings();
  const result = await stick.sync().catch((error: unknown) => {
    console.error(`Sync failed: ${messageOf(error)}`);
    process.exit(1);
  });
  if (result) console.log(`Synced: ${result.added.length} added, ${result.removed.length} removed`);
  process.exit(0);
}

const page = new StickPage(stick, loadAssets());
const address = await page.start();
console.log(`Files:  ${stick.drive}`);
console.log(`Page:   ${address}`);
if (page.hasScreen) console.log(`Screen: ${address}/mock`);
if (hasWindow) await openWindow(page.hasScreen ? `${address}/mock` : address);
if (!stick.paired) console.log("This stick isn't paired yet. Open its page to add the pairing code from the dashboard.");

let hasSentSettings = false;
for (;;) {
  if (!stick.paired) {
    hasSentSettings = false;
    await wait(500);
    continue;
  }
  if (!hasSentSettings) hasSentSettings = await stick.sendSettings().then(() => true, () => false);
  if (!(await syncAndWait(stick))) await wait(RETRY_MS);
}
