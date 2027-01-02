// The state of the dashboard, and the functions that change it.
import { computed, nextTick, reactive, readonly, shallowRef } from "vue";
import type { CableFirmware, Folder, LibraryFile, NewFirmware, Selection, ServerStorage, Stick, StickSettings } from "../../src/types.ts";
import { fileFromLink, isFileLink } from "./lib/file-link.ts";
import { messageOf } from "./lib/format.ts";
import { toggle } from "../../src/selection.ts";
import { type Item, type Kind, type Place, Tree } from "../../src/tree.ts";

const state = reactive({
  /** Null until we know it. */
  signedIn: null as boolean | null,
  setupNeeded: false,
  version: "",
  hash: location.hash,
});
export const session = readonly(state);
addEventListener("hashchange", () => {
  state.hash = location.hash;
  if (state.signedIn) void openLink();
});

interface Library {
  folders: Folder[];
  files: LibraryFile[];
  maxUploadBytes: number;
  storage: ServerStorage | null;
  trashCount: number;
  /** The ports of the server, if it has its own certificate and there is no reverse proxy. */
  ports: { http: number; https: number } | null;
  inDocker: boolean;
}
export const library = shallowRef<Library>({
  folders: [], files: [], maxUploadBytes: 0, storage: null, trashCount: 0, ports: null, inDocker: false,
});
export const sticks = shallowRef<Stick[]>([]);
/** The http address of the server, or the address of the reverse proxy. */
export const httpServer = computed(() => {
  const { ports } = library.value;
  return ports ? `http://${location.hostname}:${ports.http}` : location.origin;
});
/** The address of the server for sticks. At home that's http. Sticks find the https address themselves. */
export const stickServer = computed(() => {
  const { ports, inDocker } = library.value;
  return ports && inDocker ? `https://${location.hostname}:${ports.https}` : httpServer.value;
});
export const tree = computed(() => new Tree(library.value.folders, library.value.files));

// Pages

export const pageOf = (folderId: number | null): string => (folderId === null ? "#library" : `#library/${folderId}`);

/** The current page from the URL, for example "#library/12" for folder 12 and "#sticks/3" for the files on stick 3. */
export const page = computed(() => {
  const [name, text] = state.hash.slice(1).split("/");
  const id = Number(text);
  if (name === "sticks") return { name, stick: sticks.value.find((stick) => stick.id === id), folder: undefined } as const;
  if (name === "changelog") return { name, part: text === "firmware" ? "firmware" : "server", stick: undefined, folder: undefined } as const;
  if (name === "trash" || name === "logs") return { name, stick: undefined, folder: undefined } as const;
  return { name: "library", stick: undefined, folder: tree.value.folder(id) } as const;
});

/** The file that is open in the library. */
export const openFileId = shallowRef<number | null>(null);
/** True on a phone while a file is open. */
export const showsFilePage = shallowRef(false);

/** True if the settings are open. */
export const showsSettings = computed(() => state.hash === "#settings");

/** Open the file if the address is a link from a stick. */
async function openLink(): Promise<void> {
  if (!isFileLink(location.hash)) return;
  const file = fileFromLink(location.hash, tree.value, sticks.value);
  history.replaceState(null, "", pageOf(file?.folderId ?? null));
  state.hash = location.hash;
  if (!file) return showToast("This file is not in the library anymore.");
  await nextTick(); // the library closes its file when the folder changes
  openFileId.value = file.id;
}

// Layout

export type Layout = "list" | "icons" | "large";
const LAYOUT_KEY = "netstick-layout";
const saved = localStorage.getItem(LAYOUT_KEY);
/** How the library shows files. This is saved in the browser. */
export const layout = shallowRef<Layout>(saved === "list" || saved === "large" ? saved : "icons");

export function setLayout(value: Layout): void {
  layout.value = value;
  localStorage.setItem(LAYOUT_KEY, value);
}

// Messages

export const toast = shallowRef<{ text: string; undo?: () => void } | null>(null);
/** The dialogs that are open, the last one is on top. */
export const openDialogs = shallowRef<HTMLDialogElement[]>([]);
let toastTimer: ReturnType<typeof setTimeout> | undefined;

/** Show a message. With `undo` it also has an undo button. */
export function showToast(text: string, undo?: () => void): void {
  toast.value = { text, undo };
  clearTimeout(toastTimer);
  toastTimer = setTimeout(hideToast, undo ? 10000 : 4000);
}

export function hideToast(): void {
  clearTimeout(toastTimer);
  toast.value = null;
}

// Server

/** An error from the server, with a message for the user. */
export class ApiError extends Error {
  /** True if there is another file with this name, and you can replace it. */
  readonly canReplace: boolean;
  constructor(message: string, canReplace: boolean) {
    super(message);
    this.canReplace = canReplace;
  }
}

/** Send a request to the server. Throws an error with a message for the user if it fails. */
export async function api<T = unknown>(method: string, path: string, body?: unknown): Promise<T> {
  const isBytes = body instanceof Uint8Array;
  let response: Response;
  try {
    response = await fetch(path, {
      method,
      headers: { "X-NetStick": "1", ...(body ? { "Content-Type": isBytes ? "application/octet-stream" : "application/json" } : {}) },
      body: isBytes ? (body as Uint8Array<ArrayBuffer>) : body ? JSON.stringify(body) : undefined,
    });
  } catch {
    throw new Error("Can't reach the server.");
  }
  const answer = response.status === 204 ? null : await response.json().catch(() => null);
  if (response.status === 401 && path !== "/api/login") state.signedIn = false;
  if (!response.ok) throw new ApiError(answer?.error ?? `The server answered ${response.status}.`, answer?.canReplace === true);
  return answer as T;
}

export async function start(): Promise<void> {
  const answer = await api<{ signedIn: boolean; setupNeeded: boolean; version?: string }>("GET", "/api/session");
  if (answer.signedIn) await refresh();
  Object.assign(state, { version: "", ...answer });
  if (answer.signedIn) await openLink();
}

export async function signOut(): Promise<void> {
  await api("POST", "/api/logout").catch(() => {});
  showSignIn();
}

export function showSignIn(): void {
  state.signedIn = false;
}

export async function refresh(): Promise<void> {
  [library.value, sticks.value] = await Promise.all([
    api<typeof library.value>("GET", "/api/library"),
    api<Stick[]>("GET", "/api/sticks"),
  ]);
}

/** Get the sticks again, unless something else changed in the meantime. */
async function refreshSticks(): Promise<void> {
  const before = sticks.value;
  const latest = await api<Stick[]>("GET", "/api/sticks");
  if (sticks.value === before) sticks.value = latest;
}

/** Keep the sticks up to date while they are on the screen. This is faster while a stick is syncing. */
export function watchSticks(): () => void {
  let timer: ReturnType<typeof setTimeout>;
  let stopped = false;
  const next = () => {
    if (stopped) return;
    timer = setTimeout(async () => {
      if (!document.hidden) await refreshSticks().catch(() => {});
      next();
    }, sticks.value.some((stick) => stick.progress || stick.firmwareUpdate?.state === "copying") ? 1000 : 5000);
  };
  next();
  return () => {
    stopped = true;
    clearTimeout(timer);
  };
}

/**
 * Run an action, get the latest data and show a message. `undo` is an action too.
 * @returns True if the action succeeded
 */
export async function act(work: () => Promise<unknown>, done?: string | null, undo?: () => Promise<unknown>): Promise<boolean> {
  try {
    await work();
    await refresh();
    if (done) showToast(done, undo && (() => void act(undo)));
    return true;
  } catch (error) {
    showToast(messageOf(error));
    return false;
  }
}

// Files and folders

export function rename(kind: Kind, item: Item, name: string): Promise<boolean> {
  const patch = (value: string) => api("PATCH", `/api/${kind}s/${item.id}`, { name: value });
  return act(() => patch(name), `Renamed to ${name}`, () => patch(item.name));
}

export function move(kind: Kind, item: Item, folderId: number | null): Promise<boolean> {
  const patch = (id: number | null) => api("PATCH", `/api/${kind}s/${item.id}`, { [kind === "folder" ? "parentId" : "folderId"]: id });
  const old = tree.value.parentOf(kind, item.id);
  return act(() => patch(folderId), `${item.name} moved to ${tree.value.folder(folderId)?.name ?? "Root"}`, () => patch(old));
}

export async function remove(kind: Kind, item: Item): Promise<void> {
  const wasOpen = kind === "folder" && page.value.folder?.id === item.id;
  const parentId = tree.value.parentOf(kind, item.id);
  let trashId = 0;
  await act(async () => {
    ({ trashId } = await api<{ trashId: number }>("DELETE", `/api/${kind}s/${item.id}`));
    if (wasOpen) location.hash = pageOf(parentId);
  }, `${item.name} deleted`, async () => {
    await api("POST", `/api/trash/${trashId}/restore`);
    if (wasOpen) location.hash = pageOf(item.id);
  });
}

/** Save new contents for a file. Throws an error with a message for the user if it fails. */
export async function changeContents(file: LibraryFile, oldBytes: Uint8Array, bytes: Uint8Array): Promise<void> {
  const put = (old: string, contents: Uint8Array) => api<LibraryFile>("PUT", `/api/files/${file.id}/content?old=${old}`, contents);
  const { sha256 } = await put(file.sha256, bytes);
  await refresh();
  showToast(`${file.name} saved`, () => void act(() => put(sha256, oldBytes)));
}

/** The item that is being dragged. */
export const dragged = shallowRef<{ kind: Kind; item: Item } | null>(null);

// Sticks

/** Pairing codes to show, by stick id. */
export const pairCodes = reactive(new Map<number, string>());

export async function newPairCode(stick: Stick): Promise<void> {
  const { pairCode } = await api<{ pairCode: string }>("POST", `/api/sticks/${stick.id}/pair-code`);
  pairCodes.set(stick.id, pairCode);
}

/** Change a setting of a stick. With a message there is also an undo button. */
export function updateStick(stick: Stick, change: Partial<Pick<Stick, "name" | "basePath" | "mirror">>, done?: string): Promise<boolean> {
  const patch = (values: object) => api("PATCH", `/api/sticks/${stick.id}`, values);
  const old = Object.fromEntries(Object.keys(change).map((key) => [key, stick[key as keyof typeof change]]));
  return act(() => patch(change), done, done ? () => patch(old) : undefined);
}

/** Change a setting on the stick itself. This waits until the stick has it. */
export function changeDevice(stick: Stick, change: Omit<StickSettings, "name">, done: string): Promise<boolean> {
  showToast("Sending this to the stick…");
  return act(() => api("PATCH", `/api/sticks/${stick.id}/device`, change), done);
}

/** How to install firmware with the cable. */
export const GITHUB = "https://github.com/MJLHThomassen/NetStick";
export const INSTALL_HELP = `${GITHUB}/blob/main/firmware/README.md#put-it-on-a-board`;
export const DOCKER_FOLDER_HELP = `${GITHUB}/blob/main/docs/manual.md#use-your-own-folder-with-docker`;

/** The changes in the newest firmware versions, newest first. */
export const firmwareNotes = shallowRef<NewFirmware["notes"]>([]);
/** The newest firmware to install with the cable, or null if there is none. */
export const cableFirmware = shallowRef<CableFirmware | null>(null);
/** The port of the server for https, or null if it has none. */
export const httpsPort = shallowRef<number | null>(null);
/** The https address of the server in the home network, or null if the server doesn't know it. */
export const httpsAddress = shallowRef<string | null>(null);

export async function loadCableFirmware(): Promise<void> {
  const answer = await api<{ cable: CableFirmware | null; notes: NewFirmware["notes"]; httpsPort: number | null; httpsAddress: string | null }>("GET", "/api/firmware");
  cableFirmware.value = answer.cable;
  firmwareNotes.value = answer.notes;
  httpsPort.value = answer.httpsPort;
  httpsAddress.value = answer.httpsAddress;
}

/** The sticks with older firmware that are not updating now. */
export const sticksWithOldFirmware = computed(() =>
  sticks.value.filter(({ newFirmware, firmwareUpdate }) => newFirmware && (!firmwareUpdate || firmwareUpdate.state === "failed")));

/** Check if the firmware of a stick can be updated now. */
export const canUpdateFirmware = ({ newFirmware, firmwareUpdate, online }: Stick): boolean =>
  newFirmware !== null && online && (!firmwareUpdate || firmwareUpdate.state === "failed");

/** Update the firmware of these sticks. If one fails, the others still update. */
export function startFirmwareUpdate(chosen: Stick[]): Promise<boolean> {
  return act(async () => {
    const results = await Promise.allSettled(chosen.map((stick) => api("POST", `/api/sticks/${stick.id}/firmware`)));
    const failed = results.find((result) => result.status === "rejected");
    if (failed) {
      await refresh();
      throw failed.reason;
    }
  });
}

/** Open the page of a stick in a new tab. The code in the link gives access, so you don't have to press the button on the stick. */
export async function openStick(stick: Stick, address: string): Promise<void> {
  // Open the tab right away, because the browser blocks it if we wait for the server first.
  const tab = window.open("", "_blank");
  if (tab) tab.document.body.textContent = `Opening ${stick.name}…`;
  const { code } = await api<{ code: string | null }>("POST", `/api/sticks/${stick.id}/open`).catch(() => ({ code: null }));
  const url = `http://${address}/${code ? `#open=${code}` : ""}`;
  if (!tab) {
    location.href = url;
    return;
  }
  tab.opener = null;
  tab.location.replace(url);
}

/** Put one item on a stick, or take it off. */
export function assign(stick: Stick, place: Place, on: boolean): Promise<boolean> {
  const path = place.kind === "root" ? "root" : `${place.kind}s/${place.id}`;
  return act(() => api(on ? "PUT" : "DELETE", `/api/sticks/${stick.id}/${path}`));
}

let lastChange: Promise<unknown> = Promise.resolve();

/** Put an item on a stick or take it off, also if it is there through a folder. */
export function toggleOnStick(stickId: number, place: Place): void {
  // Wait for the last change before starting a new one, so quick clicks don't undo each other.
  lastChange = lastChange.then(async () => {
    const stick = sticks.value.find((other) => other.id === stickId);
    if (!stick) return;
    const { list, message } = toggle(tree.value, stick, place);
    const old: Selection = stick.mirror ? stick.leftOut : { root: stick.root, folderIds: stick.folderIds, fileIds: stick.fileIds };
    const put = (contents: Selection) => api("PUT", `/api/sticks/${stickId}/${stick.mirror ? "left-out" : "contents"}`, contents);
    await act(() => put(list), message, message ? () => put(old) : undefined);
  });
}
