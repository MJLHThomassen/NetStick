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
  /** Newer firmware than the stick has, or null if there is none. */
  newFirmware: NewFirmware | null;
  /** The firmware update that is going on or that failed. */
  firmwareUpdate: FirmwareUpdate | null;
}

export interface NewFirmware {
  version: string;
  /** The changes since the version on the stick, newest first. */
  notes: { version: string; text: string }[];
  /** The page of the release on GitHub. */
  page: string;
  /** True if the firmware on the stick is too old to update over Wi-Fi. */
  needsCable: boolean;
  /** The address of the file to install with the cable, or null if we don't know which one is right for this stick. */
  cableFile: string | null;
}

/** The newest firmware, as files to install with the cable. */
export interface CableFirmware {
  version: string;
  /** `erases` is true if installing it over firmware 0.8 or older erases the files in the board itself. */
  files: { board: string; name: string; url: string; erases: boolean }[];
}

export interface FirmwareUpdate {
  version: string;
  size: number;
  bytesDone: number;
  /** After copying, the stick waits until the machine doesn't use the drive. */
  state: "copying" | "waiting" | "restarting" | "failed";
  error: string | null;
  /** True if the stick should have been back already. */
  isLate: boolean;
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
  /** The type of board, or null if the stick can't update its firmware over Wi-Fi. */
  updateBoard: string | null;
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
