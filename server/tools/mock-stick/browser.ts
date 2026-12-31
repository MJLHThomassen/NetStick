// Opens pages on this computer.
import { spawn } from "node:child_process";

/**
 * Try to start a program.
 * @returns True if it worked
 */
function run(command: string, args: string[]): Promise<boolean> {
  return new Promise((resolve) => {
    const program = spawn(command, args, { stdio: "ignore", detached: true, windowsHide: true });
    program.on("error", () => resolve(false));
    program.on("exit", (code) => resolve(code === 0));
    program.unref();
  });
}

/**
 * Open a page in the default browser.
 * @returns True if it worked
 */
export function openInBrowser(address: string): Promise<boolean> {
  if (process.platform === "win32") return run("cmd", ["/c", "start", "", address]);
  return run(process.platform === "darwin" ? "open" : "xdg-open", [address]);
}

/** Open the window with the screen. On Windows it has no address bar. */
export async function openWindow(address: string): Promise<void> {
  const isOpen = process.platform === "win32" && (await run("cmd", ["/c", "start", "", "msedge", `--app=${address}`, "--window-size=480,540"]));
  if (!isOpen) await openInBrowser(address);
}
