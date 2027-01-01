// Starts the server that the installers put on a computer:
//   node src/installed.ts <folder>
// The folder gets the data of the server, its ports, a log and the address of the dashboard.
import { appendFileSync, existsSync, mkdirSync, readFileSync, renameSync, rmSync, writeFileSync } from "node:fs";
import { createServer as createHttpServer } from "node:http";
import { createServer } from "node:net";
import { join } from "node:path";
import { loadConfig } from "./config.ts";
import { copyData, prepareFolder, removeData } from "./data-folder.ts";
import { HttpError } from "./errors.ts";
import { startServer, stopOnSignal } from "./start.ts";

interface Ports {
  http: number;
  https: number;
}

const folder = process.argv[2];
if (!folder) throw new Error("Add the folder for the data of NetStick.");
mkdirSync(folder, { recursive: true });

const logFile = join(folder, "netstick.log");
const addressFile = join(folder, "address.txt");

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

// Nobody sees the output of a program that starts with the computer, so errors go in the log.
writeFileSync(logFile, "");
process.on("uncaughtException", (error) => {
  appendFileSync(logFile, `${error.stack}\n`);
  console.error(error);
  process.exit(1);
});

// The installers wait for this file, and then the server has to be ready.
rmSync(addressFile, { force: true });

const { http, https } = await getPorts();
const address = `http://localhost:${http}/`;
let setupCode: string | null = null;
let started = false;
/** Save the address that opens the dashboard. */
const saveAddress = () => writeFileSync(addressFile, `${address}${setupCode ? `#setup=${setupCode}` : ""}\n`);

/** This file has the folder for the data, if somebody chose another one. The uninstallers read it too. */
const choiceFile = join(folder, "data-folder.txt");
let dataDir = join(folder, "data");
if (existsSync(choiceFile)) {
  dataDir = readFileSync(choiceFile, "utf8").trim();
  // Don't start with an empty library if the disk is gone.
  if (!existsSync(join(dataDir, "netstick.db"))) throw new Error(`Your files are not in ${dataDir}. Connect the disk and start NetStick again.`);
}

let stop = await start(null);
stopOnSignal(() => stop());
started = true;
saveAddress();

/** Start the server with the folder for the data. */
function start(problem: string | null): Promise<() => Promise<void>> {
  let moving = false;
  return startServer(
    { ...loadConfig(), port: http, publicPort: http, httpsPort: https, publicHttpsPort: https, dataDir },
    {
      logFile,
      dataFolder: {
        path: dataDir,
        setIn: "dashboard",
        problem,
        async move(path) {
          if (moving) throw new HttpError(409, "Your files are already moving.");
          moving = true;
          try {
            const target = await prepareFolder(path, dataDir);
            setTimeout(() => void moveData(target), 100); // first send the answer
          } catch (error) {
            moving = false;
            throw error;
          }
        },
      },
      announceSetupCode: (code) => {
        setupCode = code;
        if (started) saveAddress();
      },
    },
  );
}

/** Move the data to another folder. The server stops for that, and starts again. */
async function moveData(target: string): Promise<void> {
  const old = dataDir;
  let problem: string | null = null;
  await stop();
  // The dashboard, the sticks and the icon in Windows can see that the server is busy.
  const busy = createHttpServer((request, response) => {
    const isHealth = request.url === "/api/health";
    response.writeHead(isHealth ? 200 : 503, { "Content-Type": "application/json" });
    response.end(JSON.stringify(isHealth ? { ok: true } : { error: "NetStick is moving your files." }));
  });
  busy.listen(http, "0.0.0.0");
  try {
    await copyData(old, target);
    // Replace the file in one step, so it's never half written.
    writeFileSync(`${choiceFile}.new`, `${target}\n`);
    renameSync(`${choiceFile}.new`, choiceFile);
    dataDir = target;
  } catch (error) {
    appendFileSync(logFile, `${(error as Error).stack}\n`);
    problem = `Your files didn't move, and they are still in the old folder. ${(error as Error).message}`;
    await removeData(target);
  }
  await new Promise((resolve) => {
    busy.close(resolve);
    busy.closeAllConnections();
  });
  stop = await start(problem);
  // The server works with the copy now, so the old one can go.
  if (!problem) await removeData(old).catch((error) => appendFileSync(logFile, `Can't delete the old files: ${error.message}\n`));
}
