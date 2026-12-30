// Which files are on a stick. Normally the stick has the files and folders that you chose.
// A stick that mirrors the server has everything, except the files and folders that are left out.
import type { Selection, Stick } from "../../../src/types.ts";
import type { Place, Tree } from "./tree.ts";

export type Check = "true" | "false" | "mixed";
type StickFiles = Pick<Stick, "mirror" | "leftOut"> & Selection;

/** Get the list that a stick uses now: the chosen files, or the ones left out of the mirror. */
const listOf = (stick: StickFiles): Selection =>
  stick.mirror ? stick.leftOut : { root: stick.root, folderIds: stick.folderIds, fileIds: stick.fileIds };

/**
 * Find the folder that puts an item in a list, not counting the item itself.
 * @returns The name of the folder, or null if there is none
 */
function listedThrough(tree: Tree, list: Selection, place: Place): string | null {
  if (place.kind === "root") return null;
  const parentId = tree.parentOf(place.kind, place.id);
  if (place.kind === "file" && parentId === null) return list.root ? "Root" : null;
  return tree.pathTo(parentId).find((folder) => list.folderIds.includes(folder.id))?.name ?? null;
}

/** Check if an item is on a stick. `through` is the name of the folder that decides this, if it isn't the item itself. */
export function placeOnStick(tree: Tree, stick: StickFiles, place: Place): { on: boolean; through: string | null } {
  const list = listOf(stick);
  const through = listedThrough(tree, list, place);
  const itself = place.kind === "root" ? list.root : (place.kind === "folder" ? list.folderIds : list.fileIds).includes(place.id);
  return { on: (through !== null || itself) !== stick.mirror, through };
}

export interface FolderState {
  files: number;
  filesOn: number;
  check: Check;
}

export interface Overview {
  root: FolderState;
  folders: Map<number, FolderState>;
  /** Ids of the files that are on the stick. */
  files: Set<number>;
}

/** Count the files in each folder, and how many of them are on the stick. */
export function overview(tree: Tree, stick: StickFiles): Overview {
  const list = listOf(stick);
  const listedFolders = new Set(list.folderIds);
  const listedFiles = new Set(list.fileIds);
  const folders = new Map<number, FolderState>();
  const files = new Set<number>();

  /** Make the state of a folder. `changes` is true if something inside it is in the list. */
  const stateOf = (all: number, on: number, listed: boolean, changes: boolean): FolderState => {
    let check: Check;
    if (listed) check = stick.mirror ? "false" : "true";
    else if (stick.mirror) check = !changes ? "true" : on > 0 || all === 0 ? "mixed" : "false";
    else check = on > 0 ? "mixed" : "false";
    return { files: all, filesOn: on, check };
  };
  const countFiles = (folderId: number | null, listed: boolean) => {
    const inside = tree.filesIn(folderId);
    let on = 0;
    let changes = false;
    for (const file of inside) {
      changes ||= listedFiles.has(file.id);
      if ((listed || listedFiles.has(file.id)) === stick.mirror) continue;
      files.add(file.id);
      on++;
    }
    return { all: inside.length, on, changes };
  };
  const visit = (folderId: number, parentListed: boolean) => {
    const listed = parentListed || listedFolders.has(folderId);
    const total = countFiles(folderId, listed);
    for (const folder of tree.foldersIn(folderId)) {
      const inside = visit(folder.id, listed);
      total.all += inside.all;
      total.on += inside.on;
      total.changes ||= inside.changes;
    }
    folders.set(folderId, stateOf(total.all, total.on, listed, total.changes));
    return { ...total, changes: total.changes || listed };
  };
  for (const folder of tree.foldersIn(null)) visit(folder.id, false);
  const loose = countFiles(null, list.root);
  return { root: stateOf(loose.all, loose.on, list.root, loose.changes), folders, files };
}

/** Put an item in a list. It replaces everything inside it. */
function add(tree: Tree, list: Selection, place: Place): Selection {
  if (place.kind === "root") {
    return { ...list, root: true, fileIds: list.fileIds.filter((id) => tree.file(id)?.folderId !== null) };
  }
  if (place.kind === "file") return { ...list, fileIds: [...new Set([...list.fileIds, place.id])] };
  const cleared = clear(tree, list, place.id);
  return { ...cleared, folderIds: [...cleared.folderIds, place.id] };
}

/** Take a folder and everything inside it out of a list. */
function clear(tree: Tree, list: Selection, folderId: number): Selection {
  const inside = (id: number | null) => tree.pathTo(id).some((folder) => folder.id === folderId);
  return {
    ...list,
    folderIds: list.folderIds.filter((id) => !inside(id)),
    fileIds: list.fileIds.filter((id) => !inside(tree.file(id)?.folderId ?? null)),
  };
}

/**
 * Take an item out of a list. If it is in the list through a folder, the rest of that folder is put in one by one.
 * @returns The new list, and the name of the folder that is not in the list as a whole anymore
 */
function take(tree: Tree, list: Selection, place: Place): { list: Selection; split: string | null } {
  if (place.kind === "root") {
    return { list: { ...list, root: false, fileIds: list.fileIds.filter((id) => tree.file(id)?.folderId !== null) }, split: null };
  }
  const parentId = tree.parentOf(place.kind, place.id);
  if (place.kind === "file" && parentId === null && list.root) {
    const others = tree.filesIn(null).map((file) => file.id).filter((id) => id !== place.id);
    return { list: { ...list, root: false, fileIds: [...new Set([...list.fileIds, ...others])] }, split: "Root" };
  }

  const path = tree.pathTo(parentId);
  const top = path.findIndex((folder) => list.folderIds.includes(folder.id));
  if (top >= 0) {
    const folderIds = new Set(list.folderIds);
    const fileIds = new Set(list.fileIds);
    // The folders on the way to the item are split too.
    const onTheWay = new Set(path.map((folder) => folder.id));
    if (place.kind === "folder") onTheWay.add(place.id);
    for (const folder of path.slice(top)) {
      folderIds.delete(folder.id);
      for (const child of tree.foldersIn(folder.id)) if (!onTheWay.has(child.id)) folderIds.add(child.id);
      for (const file of tree.filesIn(folder.id)) fileIds.add(file.id);
    }
    if (place.kind === "file") fileIds.delete(place.id);
    return { list: { ...list, folderIds: [...folderIds], fileIds: [...fileIds] }, split: path[top]!.name };
  }
  if (place.kind === "folder") return { list: clear(tree, list, place.id), split: null };
  return { list: { ...list, fileIds: list.fileIds.filter((id) => id !== place.id) }, split: null };
}

/**
 * Change if an item is on a stick.
 * @returns The new list, and a message if a folder is not in the list as a whole anymore
 */
export function toggle(tree: Tree, stick: StickFiles, place: Place): { list: Selection; message: string | null } {
  const now = overview(tree, stick);
  const isOn =
    place.kind === "file" ? now.files.has(place.id) : (place.kind === "root" ? now.root : now.folders.get(place.id))?.check === "true";
  const list = listOf(stick);
  // With the mirror, taking something off the stick means adding it to the list.
  if (isOn === stick.mirror) return { list: add(tree, list, place), message: null };
  const { list: next, split } = take(tree, list, place);
  const message = split && `New files in ${split} are ${stick.mirror ? "" : "not "}added automatically ${stick.mirror ? "again" : "anymore"}`;
  return { list: next, message };
}
