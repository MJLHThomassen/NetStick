export interface Config {
  port: number;
  /** The port that sticks use. Docker can publish it on another port. */
  publicPort: number;
  /** The port for https. 0 to turn https off. */
  httpsPort: number;
  /** The https port that browsers use. Docker can publish it on another port. */
  publicHttpsPort: number;
  host: string;
  dataDir: string;
  maxUploadBytes: number;
  /** Number of reverse proxies in front of the server. */
  trustProxyHops: number;
  /** Time between two syncs of a stick. */
  pollSeconds: number;
  /** The list of firmware releases on GitHub. Empty to not look for new firmware. */
  firmwareUrl: string;
}

function wholeNumber(name: string, fallback: number, min: number, max: number): number {
  const text = process.env[name];
  if (text === undefined || text === "") return fallback;
  const value = Number(text);
  if (!Number.isInteger(value) || value < min || value > max) {
    throw new Error(`${name} must be a whole number from ${min} to ${max}, not "${text}"`);
  }
  return value;
}

export function loadConfig(): Config {
  const httpsPort = wholeNumber("NETSTICK_HTTPS_PORT", 8443, 0, 65535);
  const port = wholeNumber("NETSTICK_PORT", 8080, 1, 65535);
  return {
    port,
    publicPort: wholeNumber("NETSTICK_PUBLISH", port, 1, 65535),
    httpsPort,
    publicHttpsPort: httpsPort && wholeNumber("NETSTICK_PUBLISH_HTTPS", httpsPort, 1, 65535),
    host: process.env.NETSTICK_HOST || "0.0.0.0",
    dataDir: process.env.NETSTICK_DATA || "./data",
    maxUploadBytes: wholeNumber("NETSTICK_MAX_UPLOAD_MB", 100, 1, 4095) * 1024 * 1024,
    trustProxyHops: wholeNumber("NETSTICK_TRUST_PROXY", 0, 0, 10),
    pollSeconds: wholeNumber("NETSTICK_POLL_SECONDS", 30, 5, 3600),
    firmwareUrl: process.env.NETSTICK_FIRMWARE_URL ?? "https://api.github.com/repos/MJLHThomassen/NetStick/releases?per_page=100",
  };
}
