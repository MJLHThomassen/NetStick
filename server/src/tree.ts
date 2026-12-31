import { nameKey } from "./names.ts";
import type { Folder, LibraryFile } from "./types.ts";

export type Item = Folder | LibraryFile;
export type Kind = "folder" | "file";
/** A file, a folder, or the root. The root stands for all files that are not in a folder. */
export type Place = { kind: "root" } | { kind: Kind; id: number };

const byName = (a: Item, b: Item): number => a.name.localeCompare(b.name, undefined, { numeric: true, sensitivity: "base" });

/** The files and folders of the library, sorted by name and easy to look up. */
export class Tree {
  readonly folders: Folder[];
  readonly files: LibraryFile[];
  #folderById: Map<number, Folder>;
  #fileById: Map<number, LibraryFile>;
  #foldersIn: Map<number | null, Folder[]>;
  #filesIn: Map<number | null, LibraryFile[]>;

  constructor(folders: Folder[], files: LibraryFile[]) {
    this.folders = [...folders].sort(byName);
    this.files = [...files].sort(byName);
    this.#folderById = new Map(folders.map((folder) => [folder.id, folder]));
    this.#fileById = new Map(files.map((file) => [file.id, file]));
    this.#foldersIn = Map.groupBy(this.folders, (folder) => folder.parentId);
    this.#filesIn = Map.groupBy(this.files, (file) => file.folderId);
  }

  folder(id: number | null): Folder | undefined {
    return id === null ? undefined : this.#folderById.get(id);
  }

  file(id: number): LibraryFile | undefined {
    return this.#fileById.get(id);
  }

  foldersIn(id: number | null): Folder[] {
    return this.#foldersIn.get(id) ?? [];
  }

  filesIn(id: number | null): LibraryFile[] {
    return this.#filesIn.get(id) ?? [];
  }

  /**
   * Find a file by its path, for example "Flowers/rose.pes".
   * @returns The file, or undefined if it doesn't exist
   */
  fileAt(path: string): LibraryFile | undefined {
    const parts = path.split("/").map(nameKey);
    const name = parts.pop();
    let folderId: number | null = null;
    for (const part of parts) {
      const folder: Folder | undefined = this.foldersIn(folderId).find((other) => nameKey(other.name) === part);
      if (!folder) return undefined;
      folderId = folder.id;
    }
    return this.filesIn(folderId).find((file) => nameKey(file.name) === name);
  }

  /** Get all folders from the top of the library to this folder. */
  pathTo(id: number | null): Folder[] {
    const path: Folder[] = [];
    for (let folder = this.folder(id); folder; folder = this.folder(folder.parentId)) path.unshift(folder);
    return path;
  }

  pathText(id: number | null): string {
    return this.pathTo(id).map((folder) => folder.name).join(" / ");
  }

  /** Get the id of the folder that a file or folder is in. */
  parentOf(kind: Kind, id: number): number | null {
    return (kind === "folder" ? this.folder(id)?.parentId : this.file(id)?.folderId) ?? null;
  }

  /** Check if an item can be moved to this folder. */
  canMoveTo(kind: Kind, id: number, folderId: number | null): boolean {
    if (this.parentOf(kind, id) === folderId) return false;
    return kind === "file" || !this.pathTo(folderId).some((folder) => folder.id === id);
  }
}
