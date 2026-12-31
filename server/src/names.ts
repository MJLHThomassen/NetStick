import { HttpError } from "./errors.ts";

// Files in the library end up on FAT drives, so their names have to follow the FAT rules.

const RESERVED = /^(con|prn|aux|nul|com[1-9]|lpt[1-9])(\..*)?$/i;
const FORBIDDEN = /[\\/:*?"<>|\u0000-\u001f\u007f]/;

/** Maximum path length on a stick, in UTF-8 bytes. */
export const MAX_PATH_BYTES = 95;
/** Maximum number of path parts on a stick: 3 folders and the file name. */
export const MAX_PATH_PARTS = 4;
/** Names at the top of the drive that are used by the stick itself. */
const STICK_OWN_NAMES = /^(device-info\.txt$|system volume information$|netstick\.)/;

/** Get the key to compare names with. FAT ignores case, so "Rose.pes" and "ROSE.PES" are the same. */
export const nameKey = (name: string): string => name.normalize("NFC").toLowerCase();

export function cleanName(input: unknown): string {
  if (typeof input !== "string") throw new HttpError(400, "Enter a name.");
  const name = input.normalize("NFC").trim();
  if (!name) throw new HttpError(400, "Enter a name.");
  if (FORBIDDEN.test(name)) {
    throw new HttpError(400, 'A name can\'t contain \\ / : * ? " < > | or control characters.');
  }
  if (name.endsWith(".")) throw new HttpError(400, "A name can't end with a dot.");
  if (RESERVED.test(name)) throw new HttpError(400, `"${name}" is not allowed on USB drives.`);
  if (Buffer.byteLength(name) > MAX_PATH_BYTES) {
    throw new HttpError(400, `The name is too long. The maximum is ${MAX_PATH_BYTES} characters.`);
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
  if (parts.length > MAX_PATH_PARTS) return "More than 3 folders deep.";
  if (Buffer.byteLength(path) > MAX_PATH_BYTES) return `Path is longer than ${MAX_PATH_BYTES} characters.`;
  if (STICK_OWN_NAMES.test(nameKey(parts[0]!))) return "This name is used by the stick itself.";
  return null;
}

/** Check a path of a file that is already on a stick, for example "Flowers/rose.pes". */
export function checkStickPath(path: unknown): string {
  if (typeof path !== "string" || path.length > 1000) throw new HttpError(400, "The path is not valid.");
  const problem = pathProblem(path);
  if (problem) throw new HttpError(400, problem);
  if (path.split("/").some((part) => cleanName(part) !== part)) throw new HttpError(400, "This name can't be used in the library.");
  return path;
}

/** Add a number to a name, for example "rose.pes" becomes "rose-2.pes". */
export function numberedName(name: string, n: number, isFile: boolean): string {
  const dot = isFile ? name.lastIndexOf(".") : -1;
  return dot > 0 ? `${name.slice(0, dot)}-${n}${name.slice(dot)}` : `${name}-${n}`;
}
