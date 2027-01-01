import { resolve } from "node:path";
import { loadConfig } from "./config.ts";
import { startServer, stopOnSignal } from "./start.ts";

const config = loadConfig();
// In Docker the server only sees its own side of the folder, so docker-compose.yml passes the real one.
const inDocker = process.env.NETSTICK_DOCKER === "1";
const stop = await startServer(config, {
  dataFolder: {
    path: inDocker ? process.env.NETSTICK_FOLDER || "The Docker volume netstick-data" : resolve(config.dataDir),
    setIn: inDocker ? "docker" : "variable",
    problem: null,
  },
  announceSetupCode: (code) => {
    if (code) console.log(`\n  NetStick has no password yet.\n  Open the dashboard and enter this setup code:  ${code}\n`);
  },
});
stopOnSignal(stop);
