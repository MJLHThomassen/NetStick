import { loadConfig } from "./config.ts";
import { startServer } from "./start.ts";

await startServer(loadConfig(), {
  announceSetupCode: (code) => {
    console.log(`\n  NetStick has no password yet.\n  Open the dashboard and enter this setup code:  ${code}\n`);
  },
});
