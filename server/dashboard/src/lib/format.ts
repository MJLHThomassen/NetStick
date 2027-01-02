export { formatBytes } from "../../../src/format.ts";

export const count = (n: number, word: string): string => `${n} ${word}${n === 1 ? "" : "s"}`;

/** Describe how long ago something was, for example "5 minutes ago". */
export function ago(time: number): string {
  const seconds = Math.max(0, (Date.now() - time) / 1000);
  if (seconds < 90) return "just now";
  if (seconds < 3600) return `${Math.round(seconds / 60)} minutes ago`;
  if (seconds < 86400) return `${count(Math.round(seconds / 3600), "hour")} ago`;
  return `${count(Math.round(seconds / 86400), "day")} ago`;
}

export const messageOf = (error: unknown): string => (error instanceof Error ? error.message : String(error));
