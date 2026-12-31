import type { Stick, StickDevice } from "../../../src/types.ts";
import { ago } from "./format.ts";
import type { SolidIcon } from "./icons.ts";

export interface StickState {
  /** Null if there is nothing to pay attention to, for example if the stick is just turned off. */
  type: "good" | "warn" | "bad" | "new" | null;
  icon: SolidIcon;
  text: string;
  /** What people should know or do. */
  help?: string;
}

/** Describe how a stick is doing. */
export function stateOf({ paired, progress, error, upToDate, online, lastSeenAt, firmwareUpdate }: Stick): StickState {
  // A stick that was seen before was disconnected on its own page.
  if (!paired && lastSeenAt) return { type: null, icon: "usb", text: "Disconnected" };
  if (!paired) return { type: "new", icon: "usb", text: "Not paired yet" };
  if (progress) return { type: "warn", icon: "sync", text: "Syncing" };
  if (error) return { type: "bad", icon: "cross", text: "Sync failed", help: error };
  if (firmwareUpdate?.state === "failed") return { type: "bad", icon: "cross", text: "Firmware update failed" };
  if (firmwareUpdate) return { type: "warn", icon: "sync", text: "Updating the firmware" };
  if (online) {
    return upToDate ? { type: "good", icon: "check", text: "Files up to date" } : { type: "warn", icon: "hourglass", text: "Waiting to sync" };
  }
  const text = lastSeenAt ? `Offline, last seen ${ago(lastSeenAt)}` : "Offline";
  if (upToDate) return { type: null, icon: "usb", text };
  return { type: "warn", icon: "warning", text, help: "It gets the new files when it is back online." };
}

/** Check if this is a mock stick, a program on a computer. */
export function isMock(stick: Stick): boolean {
  return stick.board === "Simulated stick";
}

/** Get the address of the page of a stick. */
export function addressOf({ ip, port }: StickDevice): string {
  return port ? `${ip}:${port}` : ip;
}
