export interface Config {
  port: number;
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
  return {
    port: wholeNumber("NETSTICK_PORT", 8080, 1, 65535),
    host: process.env.NETSTICK_HOST || "0.0.0.0",
    dataDir: process.env.NETSTICK_DATA || "./data",
    maxUploadBytes: wholeNumber("NETSTICK_MAX_UPLOAD_MB", 100, 1, 4095) * 1024 * 1024,
    trustProxyHops: wholeNumber("NETSTICK_TRUST_PROXY", 0, 0, 10),
    pollSeconds: wholeNumber("NETSTICK_POLL_SECONDS", 30, 5, 3600),
    firmwareUrl: process.env.NETSTICK_FIRMWARE_URL ?? "https://api.github.com/repos/MJLHThomassen/NetStick/releases?per_page=100",
  };
}
