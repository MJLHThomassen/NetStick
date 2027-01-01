// Finds the Wi-Fi networks that this computer has saved, for the window that flashes a stick.
import { execFile } from "node:child_process";
import { networkInterfaces } from "node:os";
import { promisify } from "node:util";

/** A stick doesn't accept longer names. */
const MAX_NAME_BYTES = 32;

/**
 * Get the names of the Wi-Fi networks that this computer has saved.
 * @returns The names, or an empty list if there are none or the system doesn't tell
 */
export async function savedWifiNetworks(): Promise<string[]> {
  try {
    return cleanNames(await readNames());
  } catch {
    // This computer has no Wi-Fi, or the program isn't there.
    return [];
  }
}

/** Check if a request comes from the computer that the server runs on. */
export function isThisComputer(ip: string): boolean {
  const address = ip.replace(/^::ffff:/, "");
  return Object.values(networkInterfaces()).some((cards) => cards?.some((card) => card.address === address));
}

/** Ask the system for the names. Looking for networks nearby needs access to the location, this doesn't. */
async function readNames(): Promise<string[]> {
  if (process.platform === "win32") {
    // 65001 is UTF-8. Without it, letters like "é" arrive damaged.
    return namesFromNetsh(await run("cmd.exe", ["/d", "/c", "chcp 65001 >nul & netsh wlan show profiles"]));
  }
  if (process.platform === "darwin") {
    const device = /Hardware Port: (?:Wi-Fi|AirPort)\nDevice: (\S+)/.exec(await run("networksetup", ["-listallhardwareports"]))?.[1];
    return device ? namesFromNetworksetup(await run("networksetup", ["-listpreferredwirelessnetworks", device])) : [];
  }
  return namesFromNmcli(await run("nmcli", ["--terse", "--fields", "TYPE,NAME", "connection", "show"]));
}

async function run(program: string, args: string[]): Promise<string> {
  const { stdout } = await promisify(execFile)(program, args, { timeout: 5000, windowsHide: true });
  return stdout.replaceAll("\r", "");
}

/** Read lines like "    All User Profile     : Home". The words depend on the language of Windows. */
export function namesFromNetsh(text: string): string[] {
  return [...text.matchAll(/^ {2,}[^:\n]+ : (.+)$/gm)].map((match) => match[1]!);
}

/** Read the lines after the title. They start with a tab. */
export function namesFromNetworksetup(text: string): string[] {
  return [...text.matchAll(/^\t(.+)$/gm)].map((match) => match[1]!);
}

/** Read lines like "802-11-wireless:Home". A ":" in a name has a "\" in front. */
export function namesFromNmcli(text: string): string[] {
  return [...text.matchAll(/^802-11-wireless:(.+)$/gm)].map((match) => match[1]!.replace(/\\(.)/g, "$1"));
}

/** Remove names that are there twice, and names that a stick can't use. */
function cleanNames(names: string[]): string[] {
  return [...new Set(names)].filter((name) => name.trim() && !name.includes("\uFFFD") && Buffer.byteLength(name) <= MAX_NAME_BYTES);
}
