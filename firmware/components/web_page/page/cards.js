// The tiles and messages above the files.
import { disconnectServer, syncNow } from "./api.js";
import { progress } from "./changes.js";
import { bar, formatSignal, formatSize, formatTime, getSignalArcs, h, toast } from "./dom.js";
import { icon, wifiIcon } from "./icons.js";

const ALMOST_FULL = 0.9;
const MAX_PIECES = 20;

/**
 * Make a tile.
 * @param image The icon
 * @param look "is-good", "is-warn", "is-bad" or "is-new", or "" for a tile without a color
 */
const tile = (image, look, title, ...content) => h("section", { class: "tile " + look }, image, h("h2", {}, title), h("div", {}, content));
const small = (text) => h("span", { class: "small" }, text);

const SERVER = {
  ok: ["is-good", "Up to date"],
  waiting: ["is-warn", "Changes are waiting"],
  updating: ["is-warn", "Updating"],
  failed: ["is-bad", "Not everything copied"],
  offline: ["is-warn", "Can't be reached"],
  removed: ["is-bad", "Stick not recognized"],
  not_paired: ["is-new", "Not paired yet"],
};

/** @returns The color and the text for the state of the server */
const getServerState = (status) => SERVER[status.state] || ["", "Connecting"];

function serverTile(status) {
  const [look, text] = getServerState(status);
  const { done, total } = status.progress;
  const line = status.state === "updating" && total ? `${done} of ${total} ${total === 1 ? "file" : "files"} copied`
    : status.synced >= 0 ? `Synced ${status.synced < 60 ? "just now" : formatTime(status.synced) + " ago"}` : "Not synced since the stick started";
  const lock = status.encrypted && h("span", { class: "lock", title: "Encrypted" }, icon("lock", 14));
  const address = status.server && h("div", { class: "small" }, lock, makeServerLink(status.server));
  return tile(icon("server", 40), look, "Server", text, small(line), address);
}

function machineTile(status) {
  if (!status.machine) return tile(icon("usb", 40), "", "USB Host", "Not connected");
  if (status.driveAway) return tile(icon("usb", 40), "is-warn", "USB Host", "Drive is away", small("It comes back after the update"));
  return status.driveInUse
    ? tile(icon("usb", 40), "is-warn", "USB Host", "Using the drive", small("Changes have to wait"))
    : tile(icon("usb", 40), "is-good", "USB Host", "Connected", small("Not using the drive"));
}

function spaceTile(status) {
  const { total, free } = status.space;
  if (!total) return tile(icon("sd-card", 40), "", "Space", "Unknown", small(status.storage));
  const used = 1 - free / total;
  return tile(icon("sd-card", 40), used > ALMOST_FULL ? "is-warn" : "", "Space", formatSize(free) + " free", bar(used), small(`of ${formatSize(total)}, ${status.storage}`));
}

function wifiTile(status) {
  return tile(wifiIcon(getSignalArcs(status.rssi), 40), "is-good", "Wi-Fi", formatSignal(status.rssi), small(status.hostname + ".local"), small(status.ip));
}

/** @returns true if the stick is used without a server */
export const isAlone = (status) => status.state === "alone";

/** @returns The tiles at the top, in the same order as on the screen of the stick */
export const makeTiles = (status) => [machineTile(status), wifiTile(status), !isAlone(status) && serverTile(status), spaceTile(status)].filter(Boolean);

const STATE_ICONS = { "is-good": "check", "is-warn": "warning", "is-bad": "cross", "is-new": "usb" };

/** @returns A text with the color and icon of the state of the server */
export function makeServerState(status) {
  const [look] = getServerState(status);
  return h("span", { class: "state " + look }, icon(STATE_ICONS[look] || "hourglass"), status.message);
}

/**
 * Make a message.
 * @param look The same as for a tile
 */
export const banner = (look, title, text, ...more) => h("section", { class: "banner " + look, role: "status" }, icon(STATE_ICONS[look], 24),
  h("div", { class: "text" }, h("strong", {}, title), text && h("div", {}, text)), more);

/** @returns A link to the server. There is no link if the stick still has to find out if the address needs http or https. */
export function makeServerLink(server) {
  const name = server.replace(/^https?:\/\//, "");
  return name === server ? name : h("a", { href: server, target: "_blank", rel: "noopener", title: "Open the server" }, name);
}

/** @returns A text that says if others can read what the stick and the server send */
export const makeConnection = ({ encrypted }) => h("span", { class: "state " + (encrypted ? "is-good" : "is-warn") }, icon(encrypted ? "lock" : "warning"), encrypted ? "Encrypted" : "Not encrypted");

/** @returns One piece for every file, or a bar if there are a lot of files */
function fileProgress({ done, total }) {
  if (total > MAX_PIECES) return bar(done / total);
  return h("div", { class: "steps" }, Array.from({ length: total }, (_, i) => h("i", { class: i < done && "done" })));
}

function changesBanner(status) {
  const { count, waiting, part } = progress;
  if (!count) return null;
  const title = count === 1 ? "1 change is being saved" : `${count} changes are being saved`;
  if (waiting === "stick") return banner("is-warn", "The stick doesn't answer", "Your changes are not saved yet. Keep this page open, it tries again by itself.");
  if (waiting && status.driveInUse) return banner("is-warn", title.replace("being saved", "waiting for the machine"), "The stick saves this when the machine stops using the drive. Keep this page open until then.");
  return banner("is-warn", title, "Keep this page open and don't unplug the stick.", part > 0 && bar(part));
}

/** @returns A message about what is going on, or null */
export function makeBanner(status, conflict, question) {
  if (!status.storageOk) return banner("is-bad", "The stick can't read its " + status.storage, "Format an SD card as FAT32 on a PC, then restart the stick.");
  const own = changesBanner(status);
  if (own) return own;
  if (status.state === "updating") return banner("is-warn", "Updating the drive", "Don't unplug the stick. You can change files again when it's done.", status.progress.total > 0 && fileProgress(status.progress));
  if (question) return banner("is-warn", "The server already has a different " + question.name, "Do you want to replace the file on the server with the one from this stick?",
    h("button", { type: "button", onclick: question.replace }, "Replace it"),
    h("button", { type: "button", onclick: question.skip }, "Keep the server's file"));
  if (conflict) return banner("is-warn", conflict.name + " was not copied from the server", conflict.text,
    h("button", { type: "button", onclick: conflict.keepBoth }, "Keep both"),
    h("button", { type: "button", onclick: conflict.useServer }, "Use the server's file"));
  if (status.state === "failed") return banner("is-bad", "The last update didn't work", status.message, tryAgain());
  if (status.state === "offline") return banner("is-warn", "The stick can't reach the server", "The files on the stick still work. It tries again by itself.", tryAgain());
  if (status.state === "removed") return banner("is-bad", "The server did not recognize this stick.", "Was it removed by accident? Then pair it again. Without a server, all files on the stick become your own files.",
    h("a", { class: "button", href: "#settings" }, "Pair again"), useAlone());
  if (status.state === "not_paired") return banner("is-new", "This stick is not paired with a server", "The files on the stick still work.",
    h("a", { class: "button", href: "#settings" }, "Pair again"), useAlone());
  return null;
}

const useAlone = () => h("button", { type: "button", onclick: disconnect }, "Use without a server");

/** Disconnect the stick from its server. */
export const disconnect = () => disconnectServer().then(() => toast("The stick disconnects from the server."), (error) => toast(error.message));

const tryAgain = () => h("button", { type: "button", onclick: () => syncNow().then(() => toast("Trying again…"), (error) => toast(error.message)) }, "Try now");

/** @returns A box with the changes of one version */
export const makeVersionCard = (version, label, changes, ...more) => h("section", { class: "card panel" },
  h("h2", {}, version, label && h("span", { class: "small" }, label)), h("ul", {}, changes.map((change) => h("li", {}, change))), more);
