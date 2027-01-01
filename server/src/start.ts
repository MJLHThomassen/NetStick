import { buildApp } from "./app.ts";
import type { Config } from "./config.ts";
import { getCertificate, startHttps } from "./https.ts";

type Options = Omit<Parameters<typeof buildApp>[1], "logger" | "certificate">;

/**
 * Start the server.
 * @returns A function that stops it
 */
export async function startServer(config: Config, options: Options): Promise<() => Promise<void>> {
  const certificate = config.httpsPort ? await getCertificate(config.dataDir) : null;
  const app = await buildApp(config, { ...options, logger: true, certificate: certificate?.cert });
  await app.listen({ port: config.port, host: config.host });
  console.log(`NetStick is listening on port ${config.port}`);
  const https = certificate && (await startHttps(app, certificate, config.httpsPort, config.host));
  if (https) console.log(`NetStick is listening on port ${config.httpsPort} for https`);
  // Announce the setup code if there is no password yet.
  await app.inject("/api/session");

  return async () => {
    const httpsClosed = new Promise((resolve) => (https ? https.close(resolve) : resolve(null)));
    await app.close();
    https?.closeAllConnections();
    await httpsClosed;
  };
}

/** Stop when the system asks for it. */
export function stopOnSignal(stop: () => Promise<void>): void {
  for (const signal of ["SIGINT", "SIGTERM"] as const) {
    process.once(signal, () => void stop().then(() => process.exit(0)));
  }
}
