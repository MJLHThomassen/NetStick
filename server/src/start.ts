import { buildApp } from "./app.ts";
import type { Config } from "./config.ts";
import { getCertificate, startHttps } from "./https.ts";

/** Start the server. It stops when the system asks for it. */
export async function startServer(config: Config, options: { logFile?: string; announceSetupCode: (code: string) => void }): Promise<void> {
  const certificate = config.httpsPort ? await getCertificate(config.dataDir) : null;
  const app = await buildApp(config, { ...options, logger: true, certificate: certificate?.cert });

  for (const signal of ["SIGINT", "SIGTERM"] as const) {
    process.once(signal, () => void app.close().then(() => process.exit(0)));
  }

  await app.listen({ port: config.port, host: config.host });
  console.log(`NetStick is listening on port ${config.port}`);
  if (certificate) {
    await startHttps(app, certificate, config.httpsPort, config.host);
    console.log(`NetStick is listening on port ${config.httpsPort} for https`);
  }
  // Announce the setup code if there is no password yet.
  await app.inject("/api/session");
}
