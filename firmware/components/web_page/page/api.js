// Requests to the stick.

const KEY = "netstick-key";
let key = "";
try { key = localStorage.getItem(KEY) || ""; } catch {}

let openCode = ""; // from the dashboard of the server. It gives access without the button, and works once.

/**
 * Take the key or code out of the address, so that it doesn't stay in the history.
 * After a change of the hostname, the link to the new address has the key.
 */
function readAddress() {
  const [, name, value] = location.hash.match(/^#(key|open)=([0-9a-f]+)$/) || [];
  if (!name) return;
  history.replaceState(null, "", "/");
  if (name === "key") saveKey(value);
  else openCode = value;
}
readAddress();
addEventListener("hashchange", readAddress);

/** Remember the key for the next visit. */
function saveKey(newKey) {
  key = newKey;
  try { localStorage.setItem(KEY, key); } catch {}
}

/** @returns The end of a link that also gives access at another address of the stick */
export const getKeyLink = () => (key ? "#key=" + key : "");

/** An answer from the stick that is not OK. */
export class ApiError extends Error {
  constructor(status, message) {
    super(message || "Something went wrong.");
    this.status = status;
  }
  /** The drive can't be changed or read right now. */
  get busy() { return this.status === 423 || this.status === 503; }
  /** The stick doesn't know this phone or computer. */
  get locked() { return this.status === 401; }
}

const headers = () => (key ? { Authorization: "Bearer " + key } : {});

async function send(path, options = {}) {
  const response = await fetch(path, { ...options, headers: { ...headers(), ...options.headers } });
  if (!response.ok) {
    const answer = await response.json().catch(() => ({}));
    throw new ApiError(response.status, answer.error);
  }
  return response;
}

const post = async (path, body = {}) =>
  (await send(path, { method: "POST", headers: { "Content-Type": "application/json" }, body: JSON.stringify(body) })).json();

const filePath = (path) => "/api/file?path=" + encodeURIComponent(path);

export const getStatus = async () => (await send("/api/status")).json();
export const getNetworks = async () => (await send("/api/networks")).json();
export const saveSetup = (body) => post("/api/setup", body);
export const savePairing = (body) => post("/api/pair", body);
export const saveName = (name) => post("/api/name", { name });
export const disconnectServer = () => post("/api/disconnect");
/** @returns The text with what is new in every version */
export const getChangelog = async () => (await send("/changelog.md")).text();
export const saveHostname = (hostname) => post("/api/hostname", { hostname });
export const saveScreen = (screen) => post("/api/screen", screen);
/** @returns The pixels of a page of the screen, with 2 bytes for every pixel */
export const getScreenPicture = async (name, isUpright) =>
  (await send(`/api/screen/picture?page=${name}&upright=${isUpright ? 1 : 0}`)).arrayBuffer();

/**
 * Get new lines of the log as soon as they are there.
 * @param after The number of the newest line that the page has
 * @param onLine Called for every new line
 * @returns The websocket
 */
export function openLogs(after, onLine) {
  const socket = new WebSocket(`ws://${location.host}/api/logs/live`);
  socket.onopen = () => socket.send(JSON.stringify({ key, after })); // a websocket can't have our key in a header
  socket.onmessage = (event) => onLine(JSON.parse(event.data));
  return socket;
}
export const syncNow = () => post("/api/sync");
export const sendToServer = (path, replace) => post("/api/send", { path, replace });
export const checkFirmware = () => post("/api/firmware/check");
/** @returns The new firmware as { version, notes }. The notes have a version and a text. */
export const getFirmware = async () => (await send("/api/firmware")).json();
export const updateFirmware = (version) => post("/api/firmware/update", { version });
export const reconnectDrive = () => post("/api/reconnect");
export const makeFolder = (path) => post("/api/folder", { path });
export const movePath = (from, to) => post("/api/move", { from, to });
export const deletePath = (path) => post("/api/delete", { path });

/** @returns The address of a sound or video, for a player */
export function getMediaUrl(path) {
  // A player can't send the key in a header. Other websites can't use this cookie.
  document.cookie = `key=${key}; path=/api/media; SameSite=Strict`;
  return "/api/media?path=" + encodeURIComponent(path);
}

export const readFile = async (path) => (await send(filePath(path))).blob();

/**
 * Ask for access. Works after a press on the button of the stick, or with a code from the dashboard.
 * @returns true if this phone or computer has access now
 */
export async function askAccess() {
  const code = openCode;
  openCode = "";
  try {
    saveKey((await post("/api/access", code ? { code } : {})).key);
  } catch (error) {
    if (error.status === 403) return false;
    if (error instanceof TypeError) openCode = code; // the stick didn't answer, so try the code again
    throw error;
  }
  return true;
}

/**
 * Get all files and folders on the stick.
 * @returns A list of { path, size, version, own } for files and { path, folder: true } for folders
 */
export async function getFiles() {
  const lines = (await (await send("/api/files")).text()).split("\n").filter(Boolean).map((line) => JSON.parse(line));
  const end = lines.pop();
  if (!end || end.count !== lines.length) throw new ApiError(503, "The list of files is not complete.");
  return lines;
}

/** Send a file to the stick. */
export async function uploadFile(path, file, onprogress) {
  await post("/api/take"); // fails right away if the machine is using the drive
  await new Promise((resolve, reject) => {
    // fetch() can't show the progress of an upload.
    const request = new XMLHttpRequest();
    request.open("PUT", filePath(path));
    for (const [name, value] of Object.entries(headers())) request.setRequestHeader(name, value);
    request.setRequestHeader("Content-Type", "application/octet-stream");
    request.upload.onprogress = (event) => onprogress(event.loaded / (event.total || 1));
    request.onerror = () => reject(new TypeError("The stick doesn't answer."));
    request.onload = () => {
      if (request.status < 300) return resolve();
      let message;
      try { message = JSON.parse(request.responseText).error; } catch {}
      reject(new ApiError(request.status, message));
    };
    request.send(file);
  });
}

/**
 * Get the log of the firmware.
 * @param after Only lines with a higher id
 * @returns The lines, oldest first
 */
export const getLogs = async (after) => (await (await send(`/api/logs?after=${after}`)).text()).split("\n").filter(Boolean).map((line) => JSON.parse(line));

/** @returns Everything that the stick wrote to its serial port since the start */
export const getWholeLog = async () => (await send("/api/logs/all")).text();
