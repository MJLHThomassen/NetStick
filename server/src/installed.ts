// Starts the server that the installers put on a computer:
//   node src/installed.ts <folder>
// The folder gets the data of the server, its ports, a log and the address of the dashboard.
import { appendFileSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { createServer } from "node:net";
import { join } from "node:path";
import { loadConfig } from "./config.ts";
import { startServer } from "./start.ts";

interface Ports {
  http: number;
  https: number;
}

const folder = process.argv[2];
if (!folder) throw new Error("Add the folder for the data of NetStick.");
mkdirSync(folder, { recursive: true });

const logFile = join(folder, "netstick.log");
const addressFile = join(folder, "address.txt");
/** Windows opens this file in the browser. */
const windowsLink = join(folder, "NetStick.url");

/** Check if no other program uses a port. */
async function isFree(port: number): Promise<boolean> {
  for (const host of ["0.0.0.0", "127.0.0.1"]) {
    const free = await new Promise<boolean>((resolve) => {
      const server = createServer();
      server.once("error", () => resolve(false));
      server.listen(port, host, () => server.close(() => resolve(true)));
    });
    if (!free) return false;
  }
  return true;
}

/** Get the ports of the server. Chooses them the first time. The sticks remember them, so they never change after that. */
async function getPorts(): Promise<Ports> {
  const path = join(folder!, "ports.json");
  if (existsSync(path)) return JSON.parse(readFileSync(path, "utf8"));
  for (let http = 7842; http < 8042; http += 2) {
    if ((await isFree(http)) && (await isFree(http + 1))) {
      const ports = { http, https: http + 1 };
      writeFileSync(path, JSON.stringify(ports));
      return ports;
    }
  }
  throw new Error("All ports from 7842 to 8041 are in use.");
}

/** Save the address that opens the dashboard. */
function saveAddress(address: string): void {
  writeFileSync(addressFile, `${address}\n`);
  if (process.platform === "win32") writeFileSync(windowsLink, `[InternetShortcut]\r\nURL=${address}\r\n`);
}

// Nobody sees the output of a program that starts with the computer, so errors go in the log.
writeFileSync(logFile, "");
process.on("uncaughtException", (error) => {
  appendFileSync(logFile, `${error.stack}\n`);
  console.error(error);
  process.exit(1);
});

// The installers wait for these files, and then the server has to be ready.
rmSync(addressFile, { force: true });
rmSync(windowsLink, { force: true });

const { http, https } = await getPorts();
const address = `http://localhost:${http}/`;
let setupCode = "";
let started = false;
const showAddress = () => saveAddress(setupCode ? `${address}#setup=${setupCode}` : address);
await startServer(
  { ...loadConfig(), port: http, publicPort: http, httpsPort: https, publicHttpsPort: https, dataDir: join(folder, "data") },
  {
    logFile,
    announceSetupCode: (code) => {
      setupCode = code;
      if (started) showAddress();
    },
  },
);
started = true;
showAddress();
