// Checks for the settings of a stick, for the server and the mock stick.
import type { ScreenSettings } from "./types.ts";

/**
 * Check the settings of the screen.
 * @returns The settings, or null if they are wrong
 */
export function readScreen(value: unknown): ScreenSettings | null {
  const { turn, seconds, hidden } = Object(value) as Record<string, unknown>;
  const isName = (name: unknown) => typeof name === "string" && /^[a-z]{1,20}$/.test(name);
  const isValid =
    [0, 90, 180, 270].includes(turn as number) && Number.isInteger(seconds) && (seconds as number) >= 3 && (seconds as number) <= 60 &&
    Array.isArray(hidden) && hidden.length <= 20 && hidden.every(isName);
  return isValid ? { turn: turn as number, seconds: seconds as number, hidden: hidden as string[] } : null;
}

/**
 * Check a hostname. Empty means the standard name.
 * @returns The name in small letters, or null if it is wrong
 */
export function readHostname(value: unknown): string | null {
  const name = typeof value === "string" ? value.trim().toLowerCase() : null;
  return name !== null && name.length <= 32 && /^([a-z0-9]([a-z0-9-]*[a-z0-9])?)?$/.test(name) ? name : null;
}
