import { buildApp } from "./app.ts";
import { loadConfig } from "./config.ts";

const config = loadConfig();
const app = await buildApp(config, {
  logger: true,
  announceSetupCode: (code) => {
    console.log(`\n  NetStick has no password yet.\n  Open the dashboard and enter this setup code:  ${code}\n`);
  },
});

for (const signal of ["SIGINT", "SIGTERM"] as const) {
  process.once(signal, () => void app.close().then(() => process.exit(0)));
}

await app.listen({ port: config.port, host: config.host });
console.log(`NetStick is listening on port ${config.port}`);
// Asking prints the setup code at startup, so it is in the log before anyone opens the page.
await app.inject("/api/session");
