// The page of a stick links to files in this dashboard with "#file/<hostname of the stick>/<path on the stick>".
import type { Tree } from "../../../src/tree.ts";
import type { LibraryFile, Stick } from "../../../src/types.ts";

export const isFileLink = (hash: string): boolean => hash.startsWith("#file/");

/**
 * Find the file that a link from a stick is about.
 * @returns The file, or undefined if it is not in the library
 */
export function fileFromLink(hash: string, tree: Tree, sticks: Pick<Stick, "basePath" | "device">[]): LibraryFile | undefined {
  let hostname: string, path: string;
  try {
    [hostname = "", path = ""] = hash.slice("#file/".length).split("/").map(decodeURIComponent);
  } catch {
    return undefined; // a broken link
  }
  for (const { basePath, device } of sticks) {
    const start = `${basePath}/`.toLowerCase();
    if (!basePath || device?.hostname.toLowerCase() !== hostname.toLowerCase() || !path.toLowerCase().startsWith(start)) continue;
    const file = tree.fileAt(path.slice(start.length));
    if (file) return file;
  }
  return tree.fileAt(path);
}
