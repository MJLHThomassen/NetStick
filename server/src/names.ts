import { HttpError } from "./errors.ts";

// Files in the library end up on FAT drives, so their names have to follow the FAT rules.

const RESERVED = /^(con|prn|aux|nul|com[1-9]|lpt[1-9])(\..*)?$/i;
const FORBIDDEN = /[\\/:*?"<>|\u0000-\u001f\u007f]/;

/** Maximum path length on a stick, in UTF-8 bytes. */
export const MAX_PATH_BYTES = 95;
/** Maximum number of path parts on a stick: 3 folders and the file name. */
export const MAX_PATH_PARTS = 4;
/** Names that are used by the stick itself. */
const STICK_OWN_FILES = new Set(["device-info.txt", "system volume information"]);

/** Get the key to compare names with. FAT ignores case, so "Rose.pes" and "ROSE.PES" are the same. */
export const nameKey = (name: string): string => name.normalize("NFC").toLowerCase();

export function cleanName(input: unknown): string {
  if (typeof input !== "string") throw new HttpError(400, "A name is needed.");
  const name = input.normalize("NFC").trim();
  if (!name) throw new HttpError(400, "A name is needed.");
  if (FORBIDDEN.test(name)) {
    throw new HttpError(400, 'A name can\'t contain \\ / : * ? " < > | or control characters.');
  }
  if (name.endsWith(".")) throw new HttpError(400, "A name can't end with a full stop.");
  if (RESERVED.test(name)) throw new HttpError(400, `"${name}" is a name that USB drives don't allow.`);
  if (Buffer.byteLength(name) > MAX_PATH_BYTES) {
    throw new HttpError(400, `That name is too long. The limit is ${MAX_PATH_BYTES} characters.`);
  }
  return name;
}

/** Validate and clean up the base folder of a stick, for example "EMB/Embf". */
export function cleanBasePath(input: unknown): string {
  if (typeof input !== "string") throw new HttpError(400, "The folder must be text.");
  const parts = input.split("/").map((part) => part.trim()).filter(Boolean).map(cleanName);
  if (parts.length > MAX_PATH_PARTS - 1) throw new HttpError(400, "Use at most 3 folders.");
  return parts.join("/");
}

/**
 * Check if a path fits on a stick.
 * @returns The problem, or null if it fits
 */
export function pathProblem(path: string): string | null {
  const parts = path.split("/");
  if (parts.length > MAX_PATH_PARTS) return "It is more than 3 folders deep.";
  if (Buffer.byteLength(path) > MAX_PATH_BYTES) return `Its path is longer than ${MAX_PATH_BYTES} characters.`;
  if (STICK_OWN_FILES.has(nameKey(parts[0]!))) return "The stick uses this name itself.";
  return null;
}

/** Add a number to a name, for example "rose.pes" becomes "rose-2.pes". */
export function numberedName(name: string, n: number, isFile: boolean): string {
  const dot = isFile ? name.lastIndexOf(".") : -1;
  return dot > 0 ? `${name.slice(0, dot)}-${n}${name.slice(dot)}` : `${name}-${n}`;
}
