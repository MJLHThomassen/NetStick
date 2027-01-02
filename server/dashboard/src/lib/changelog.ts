import changelog from "../../../CHANGELOG.md?raw";

export interface VersionChanges {
  version: string;
  changes: string[];
}

const SEEN_KEY = "netstick-seen-version";
/** Get the version that somebody has read the changes of in this browser. */
export const seenVersion = (): string | null => localStorage.getItem(SEEN_KEY);
export const saveSeenVersion = (version: string): void => localStorage.setItem(SEEN_KEY, version);

/** Get the changes from a text with a list. Bold text becomes normal text. */
export const changesFrom = (text: string): string[] =>
  text.split("\n").filter((line) => line.startsWith("- ")).map((line) => line.slice(2).replaceAll("**", "").trim());

/**
 * Read the versions and their changes from the text of a changelog.
 * @returns The versions, newest first
 */
export function parseChangelog(text: string): VersionChanges[] {
  return text.split(/^## /m).slice(1).map((part) => {
    const [version = ""] = part.split("\n");
    return { version: version.trim(), changes: changesFrom(part) };
  });
}

export const versions = parseChangelog(changelog);
