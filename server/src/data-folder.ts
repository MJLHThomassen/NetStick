// The folder with the data of the server: the files, the database and the certificate.
// On a computer with an installed server, you can choose another folder in the dashboard.
import { execFile } from "node:child_process";
import { createHash } from "node:crypto";
import { createReadStream, existsSync } from "node:fs";
import { copyFile, mkdir, readdir, rm, rmdir, stat, statfs, writeFile } from "node:fs/promises";
import { basename, dirname, isAbsolute, join, parse, resolve } from "node:path";
import { pipeline } from "node:stream/promises";
import { promisify } from "node:util";
import { HttpError } from "./errors.ts";
import type { FolderChoices } from "./types.ts";

/** Everything that the server makes in its folder. Other files in there are not ours, so we never delete them. */
const OWN_NAMES = ["netstick.db", "netstick.db-wal", "netstick.db-shm", "https.pem", "files", "incoming"];
/** The folder that we make in the folder that somebody chooses. */
const NAME = "NetStick";
const isWindows = process.platform === "win32";

/** Get the disks of a Windows computer, for example "C:\". */
const disks = () => [..."CDEFGHIJKLMNOPQRSTUVWXYZAB"].map((letter) => `${letter}:\\`).filter((disk) => existsSync(disk));

/** Check the path of a folder that the dashboard sends. */
function checkPath(path: unknown): string {
  // Windows can't reach a network folder before somebody signs in.
  if (typeof path !== "string" || !isAbsolute(path) || /^[\\/]{2}/.test(path) || path.length > 1000) throw new HttpError(400, "This is not a folder on the server.");
  return resolve(path);
}

/** Turn an error of the disk into a message for the user. */
function diskError(error: unknown, path: string): HttpError {
  const code = (error as NodeJS.ErrnoException).code;
  if (code === "EACCES" || code === "EPERM" || code === "EROFS") return new HttpError(403, `NetStick is not allowed to use ${path}. Choose another folder.`);
  if (code === "ENOENT" || code === "ENOTDIR") return new HttpError(404, `${path} doesn't exist.`);
  if (code === "ENOSPC") return new HttpError(507, `There is not enough space in ${path}.`);
  if (code === "EEXIST") return new HttpError(409, `${path} already exists. Choose another folder.`);
  return new HttpError(500, `${path} doesn't work: ${(error as Error).message}`);
}

/**
 * Get the folders in a folder on the server.
 * @param path Leave it out to start at the top
 */
export async function listFolders(path?: unknown): Promise<FolderChoices> {
  if (path === undefined && isWindows) return { path: null, parent: null, folders: disks().map((disk) => ({ name: disk, path: disk })), target: null };
  const folder = path === undefined ? "/" : checkPath(path);
  try {
    const names = (await readdir(folder, { withFileTypes: true }))
      .filter((entry) => entry.isDirectory() && !/^[.$]|^System Volume Information$/.test(entry.name))
      .map((entry) => entry.name)
      .sort((a, b) => a.localeCompare(b));
    const isTop = parse(folder).root === folder;
    return { path: folder, parent: isTop ? null : dirname(folder), folders: names.map((name) => ({ name, path: join(folder, name) })), target: join(folder, NAME) };
  } catch (error) {
    throw diskError(error, folder);
  }
}

/** Make a new folder on the server. */
export async function makeFolder(parent: unknown, name: unknown): Promise<{ path: string }> {
  const folder = checkPath(parent);
  if (typeof name !== "string" || !name.trim() || name.length > 100 || /[\\/:*?"<>|\0]/.test(name) || /^\.|\.$/.test(name.trim())) throw new HttpError(400, "A folder can't have this name.");
  const path = join(folder, name.trim());
  await mkdir(path).catch((error) => { throw diskError(error, path); });
  return { path };
}

/** Make sure that other people who use this computer can't read a folder. */
async function protect(path: string): Promise<void> {
  if (!isWindows) return; // mkdir already did that
  // The system, the administrators and the account of the server.
  const accounts = ["S-1-5-18", "S-1-5-32-544", "S-1-5-19"].map((id) => `*${id}:(OI)(CI)F`);
  await promisify(execFile)("icacls.exe", [path, "/inheritance:r", "/grant:r", ...accounts]);
}

/**
 * Make the new folder for the data, in the folder that somebody chose. Throws an error with a message for the user if that's not possible.
 * @returns The new folder
 */
export async function prepareFolder(chosen: unknown, current: string): Promise<string> {
  const parent = checkPath(chosen);
  const inCurrent = `${parent}/`.startsWith(`${resolve(current)}/`) || (isWindows && parent.toLowerCase().startsWith(resolve(current).toLowerCase()));
  if (inCurrent) throw new HttpError(400, "NetStick already uses this folder. Choose another one.");
  const path = join(parent, NAME);
  try {
    await mkdir(path, { mode: 0o700 });
  } catch (error) {
    throw diskError(error, path);
  }
  try {
    await protect(path);
    await writeFile(join(path, "test"), "");
    await rm(join(path, "test"));
    const [disk, needed] = await Promise.all([statfs(path), sizeOf(current)]);
    if (disk.bavail * disk.bsize < needed * 1.05) throw new HttpError(507, `There is not enough space in ${parent}.`);
  } catch (error) {
    await rmdir(path).catch(() => {});
    throw error instanceof HttpError ? error : diskError(error, path);
  }
  return path;
}

/** Get the files of the server, without the uploads that are not ready. */
async function ownFiles(folder: string): Promise<string[]> {
  const files: string[] = [];
  for (const name of OWN_NAMES.filter((name) => name !== "incoming" && existsSync(join(folder, name)))) {
    if (name !== "files") files.push(name);
    else for (const entry of await readdir(join(folder, name), { recursive: true, withFileTypes: true })) {
      if (entry.isFile()) files.push(join(entry.parentPath, entry.name).slice(folder.length + 1));
    }
  }
  return files;
}

async function sizeOf(folder: string): Promise<number> {
  let bytes = 0;
  for (const name of await ownFiles(folder)) bytes += (await stat(join(folder, name))).size;
  return bytes;
}

async function hashOf(path: string): Promise<string> {
  const hash = createHash("sha256");
  await pipeline(createReadStream(path), hash);
  return hash.digest("hex");
}

/** Copy the data to another folder, and check every copy. The server has to be stopped. */
export async function copyData(from: string, to: string): Promise<void> {
  for (const name of await ownFiles(from)) {
    const [source, copy] = [join(from, name), join(to, name)];
    await mkdir(dirname(copy), { recursive: true });
    await copyFile(source, copy);
    if ((await hashOf(source)) !== (await hashOf(copy))) throw new Error(`The copy of ${name} is not right.`);
  }
}

/** Delete the data in a folder. Files that are not from the server stay. */
export async function removeData(folder: string): Promise<void> {
  for (const name of OWN_NAMES) await rm(join(folder, name), { recursive: true, force: true });
  // The installer made the first folder, so only remove our own.
  if (basename(folder) === NAME) await rmdir(folder).catch(() => {});
}
