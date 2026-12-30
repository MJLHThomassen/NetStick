// Turns the list of files into folders, and checks names.

export const nameOf = (path) => path.slice(path.lastIndexOf("/") + 1);
export const folderOf = (path) => path.slice(0, Math.max(0, path.lastIndexOf("/")));
export const join = (folder, name) => (folder ? folder + "/" + name : name);

/** @returns true if the path is the folder, or something inside it */
export const isInside = (path, folder) => path === folder || path.startsWith(folder + "/");

const byName = (a, b) => a.name.localeCompare(b.name, undefined, { numeric: true, sensitivity: "base" });

/**
 * Put files in their folders.
 * @returns The top folder: { name, path, own, folders, files }. A folder is "own" without files from the server.
 */
export function buildTree(entries) {
  const root = { name: "", path: "", own: true, folders: [], files: [] };
  const all = new Map([["", root]]);
  const getFolder = (path) => {
    let folder = all.get(path);
    if (!folder) {
      folder = { name: nameOf(path), path, own: true, folders: [], files: [] };
      all.set(path, folder);
      getFolder(folderOf(path)).folders.push(folder);
    }
    return folder;
  };
  for (const entry of entries) {
    if (entry.folder) {
      getFolder(entry.path);
      continue;
    }
    getFolder(folderOf(entry.path)).files.push({ ...entry, name: nameOf(entry.path) });
    if (entry.own) continue;
    for (let path = folderOf(entry.path); path; path = folderOf(path)) getFolder(path).own = false;
  }
  for (const folder of all.values()) {
    folder.folders.sort(byName);
    folder.files.sort(byName);
  }
  return root;
}

/** @returns The number of files in a folder and the folders in it */
export const countFiles = (folder) => folder.files.length + folder.folders.reduce((sum, inner) => sum + countFiles(inner), 0);

/** @returns true if something on the stick already has this path. The drive ignores capitals. */
export const isTaken = (entries, path) => entries.some((entry) => entry.path.toLowerCase() === path.toLowerCase());

/** @returns The path, or one like "Rose 2.pes" if it is taken */
export function freePath(entries, path) {
  const folder = folderOf(path), name = nameOf(path);
  const dot = name.lastIndexOf(".") > 0 ? name.lastIndexOf(".") : name.length;
  let free = path;
  for (let i = 2; isTaken(entries, free); i++) free = join(folder, `${name.slice(0, dot)} ${i}${name.slice(dot)}`);
  return free;
}

/** @returns What is wrong with a new name, or "" if it is fine */
export function nameProblem(entries, path, oldPath = "") {
  const name = nameOf(path);
  if (/[\\/:*?"<>|\x00-\x1f]/.test(name)) return 'A name can\'t have \\ / : * ? " < > |';
  if (/^\.|[. ]$/.test(name)) return "A name can't start with a dot, or end with a dot or space.";
  if (/^netstick\./i.test(path)) return "The stick uses this name itself.";
  if (new TextEncoder().encode(path).length > 240) return "This name is too long.";
  if (path.toLowerCase() !== oldPath.toLowerCase() && isTaken(entries, path)) return "This name is already used here.";
  return "";
}
