import type { Stick } from "../../../src/types.ts";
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
export function stateOf({ paired, progress, error, upToDate, online, lastSeenAt }: Stick): StickState {
  if (!paired) return { type: "new", icon: "usb", text: "Not paired yet" };
  if (progress) return { type: "warn", icon: "sync", text: "Syncing" };
  if (error) return { type: "bad", icon: "cross", text: "Sync failed", help: error };
  if (online) {
    return upToDate ? { type: "good", icon: "check", text: "Up to date" } : { type: "warn", icon: "hourglass", text: "Waiting to sync" };
  }
  const text = lastSeenAt ? `Offline, last seen ${ago(lastSeenAt)}` : "Offline";
  if (upToDate) return { type: null, icon: "usb", text };
  return { type: "warn", icon: "warning", text, help: "It gets the new files when it is back online." };
}

const URGENCY = ["bad", "warn", "new", "good", null];

/** Put the sticks that need attention first. */
export const byUrgency = (sticks: Stick[]): Stick[] =>
  [...sticks].sort((a, b) => URGENCY.indexOf(stateOf(a).type) - URGENCY.indexOf(stateOf(b).type));
