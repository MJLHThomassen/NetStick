import { buildApp } from "./app.ts";
import { loadConfig } from "./config.ts";
import { getCertificate, startHttps } from "./https.ts";

const config = loadConfig();
const certificate = config.httpsPort ? await getCertificate(config.dataDir) : null;
const app = await buildApp(config, {
  logger: true,
  certificate: certificate?.cert,
  announceSetupCode: (code) => {
    console.log(`\n  NetStick has no password yet.\n  Open the dashboard and enter this setup code:  ${code}\n`);
  },
});

for (const signal of ["SIGINT", "SIGTERM"] as const) {
  process.once(signal, () => void app.close().then(() => process.exit(0)));
}

await app.listen({ port: config.port, host: config.host });
console.log(`NetStick is listening on port ${config.port}`);
if (certificate) {
  await startHttps(app, certificate, config.httpsPort, config.host);
  console.log(`NetStick is listening on port ${config.httpsPort} for https`);
}
// Print the setup code if there is no password yet.
await app.inject("/api/session");
