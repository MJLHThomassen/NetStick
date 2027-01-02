// The time range for the log.
export type RangeName = "any" | "hour" | "today" | "week" | "own";
export interface TimeRange {
  name: RangeName;
  /** Only for "own": the values of the two fields, for example "2027-01-02T14:28". They can be empty. */
  from: string;
  to: string;
}

export const ANY_TIME: TimeRange = { name: "any", from: "", to: "" };
export const RANGES: { name: RangeName; label: string }[] = [
  { name: "any", label: "Any time" },
  { name: "hour", label: "Last hour" },
  { name: "today", label: "Today" },
  { name: "week", label: "Last 7 days" },
];

/**
 * Get the limits of a time range.
 * @returns The times in milliseconds since 1970. A missing one has no limit
 */
export function limitsOf({ name, from, to }: TimeRange, now = Date.now()): { from?: number; to?: number } {
  if (name === "hour") return { from: now - 3600_000 };
  if (name === "today") return { from: new Date(now).setHours(0, 0, 0, 0) };
  if (name === "week") return { from: now - 7 * 24 * 3600_000 };
  if (name === "any") return {};
  return {
    ...(from && { from: new Date(from).getTime() }),
    ...(to && { to: new Date(to).getTime() + 59_999 }), // the whole last minute
  };
}
