// Types that the server and the dashboard share.

export interface Folder {
  id: number;
  parentId: number | null;
  name: string;
}

export interface LibraryFile {
  id: number;
  folderId: number | null;
  name: string;
  size: number;
  sha256: string;
  updatedAt: number;
}

/** The storage space of the server. */
export interface ServerStorage {
  totalBytes: number;
  freeBytes: number;
  /** How much your files use, including the deleted files that are still kept. */
  fileBytes: number;
}

/** A choice of files and folders. `root` stands for all files that are not in a folder. */
export interface Selection {
  root: boolean;
  folderIds: number[];
  fileIds: number[];
}

/** How far a stick is with downloading. The totals are null if the stick didn't send them. */
export interface Progress {
  files: number | null;
  bytes: number | null;
  filesDone: number;
  bytesDone: number;
  /** The last file that the stick asked for. */
  path: string | null;
}

export interface Stick extends Selection {
  id: number;
  name: string;
  basePath: string;
  paired: boolean;
  /** True while the last pairing code can still be used. */
  pairing: boolean;
  online: boolean;
  board: string | null;
  firmware: string | null;
  lastSeenAt: number | null;
  upToDate: boolean;
  syncedAt: number | null;
  totalBytes: number | null;
  freeBytes: number | null;
  error: string | null;
  progress: Progress | null;
  /** With `mirror` everything is on the stick, except what is in `leftOut`. */
  mirror: boolean;
  leftOut: Selection;
  fileCount: number;
  fileBytes: number;
  skipped: { path: string; reason: string }[];
  /** Files on the stick that NetStick didn't put there, or null if the stick never sent them. */
  ownFiles: { count: number; at: number } | null;
  /** The settings on the stick itself, or null if its firmware doesn't send them. */
  device: StickDevice | null;
}

/** The settings of the small screen on a stick. */
export interface ScreenSettings {
  /** How far the picture is turned, in degrees. */
  turn: number;
  /** How long each page stays. */
  seconds: number;
  /** The pages that are not shown. */
  hidden: string[];
}

export interface StickDevice {
  name: string;
  hostname: string;
  ip: string;
  /** Null if the stick has no screen. */
  screen: ScreenSettings | null;
}

/** Settings to change on a stick. */
export interface StickSettings {
  name?: string;
  /** Empty for the standard name. */
  hostname?: string;
  screen?: ScreenSettings;
}

/** A temporary copy on the server of a file that is only on a stick. */
export interface StickCopy {
  id: string;
  size: number;
  bytesDone: number;
  ready: boolean;
  error: string | null;
}

/** A file on a stick that NetStick didn't put there. */
export interface OwnFile {
  path: string;
  size: number;
}

/** A deleted file or folder. */
export interface TrashItem {
  id: number;
  kind: "folder" | "file";
  name: string;
  deletedAt: number;
  fileCount: number;
  bytes: number;
}
