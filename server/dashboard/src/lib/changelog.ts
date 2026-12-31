import changelog from "../../../CHANGELOG.md?raw";

export interface VersionChanges {
  version: string;
  changes: string[];
}

const SEEN_KEY = "netstick-seen-version";
/** Get the version that somebody has read the changes of in this browser. */
export const seenVersion = (): string | null => localStorage.getItem(SEEN_KEY);
export const saveSeenVersion = (version: string): void => localStorage.setItem(SEEN_KEY, version);

/**
 * Read the versions and their changes from the text of a changelog.
 * @returns The versions, newest first
 */
export function parseChangelog(text: string): VersionChanges[] {
  return text.split(/^## /m).slice(1).map((part) => {
    const [version = "", ...lines] = part.split("\n");
    return { version: version.trim(), changes: lines.filter((line) => line.startsWith("- ")).map((line) => line.slice(2).trim()) };
  });
}

export const versions = parseChangelog(changelog);
