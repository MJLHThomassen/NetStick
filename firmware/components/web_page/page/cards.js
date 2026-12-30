// The cards and messages above the files.
import { syncNow } from "./api.js";
import { progress } from "./changes.js";
import { formatSize, formatTime, h, toast } from "./dom.js";

const dot = (look = "") => h("i", { class: "dot " + look });
const card = (title, value, ...more) => h("section", { class: "card" }, h("h2", {}, title), h("strong", {}, value), more);
const small = (text) => h("span", { class: "small" }, text);

const SERVER = {
  ok: ["", "Up to date"],
  waiting: ["busy", "Changes are waiting"],
  updating: ["busy", "Updating"],
  failed: ["warn", "Not everything copied"],
  offline: ["warn", "Can't be reached"],
  removed: ["warn", "Doesn't know this stick"],
  not_paired: ["off", "Not paired"],
};

function serverCard(status) {
  const [look, text] = SERVER[status.state] || ["busy", "Connecting"];
  const { done, total } = status.progress;
  const line = status.state === "updating" && total ? `File ${done} of ${total}`
    : status.synced >= 0 ? `Synced ${status.synced < 60 ? "just now" : formatTime(status.synced) + " ago"}` : "Not synced since the stick started";
  return card("Server", [dot(look), text], small(line));
}

function machineCard(status) {
  if (!status.machine) return card("Machine", [dot("off"), "Not connected"]);
  if (status.driveAway) return card("Machine", [dot("warn"), "Drive is away"], small("It comes back after the update"));
  return status.driveInUse
    ? card("Machine", [dot("busy"), "Using the drive"], small("Changes have to wait"))
    : card("Machine", [dot(), "Connected"], small("Not using the drive"));
}

function spaceCard(status) {
  const { total, free } = status.space;
  if (!total) return card("Space on the stick", "Unknown", small(status.storage));
  const used = h("i");
  used.style.width = 100 * (1 - free / total) + "%";
  return card("Space on the stick", formatSize(free) + " free", h("div", { class: "bar" }, used), small(`of ${formatSize(total)}, ${status.storage}`));
}

/** @returns The four cards at the top */
export const makeCards = (status) => h("div", { class: "stats" },
  spaceCard(status), serverCard(status), machineCard(status),
  card("Address", status.hostname + ".local", small(status.ip)));

const banner = (look, title, text, ...more) =>
  h("section", { class: "banner " + look, role: "status" }, h("div", {}, h("strong", {}, title), h("div", {}, text)), more);

function bar(part) {
  const inner = h("i");
  inner.style.width = part * 100 + "%";
  return h("div", { class: "bar" }, inner);
}

function changesBanner(status) {
  const { count, waiting, part } = progress;
  if (!count) return null;
  const title = count === 1 ? "1 change is being saved" : `${count} changes are being saved`;
  if (waiting === "stick") return banner("warn", "The stick doesn't answer", "Your changes are not saved yet. Keep this page open, it tries again by itself.");
  if (waiting && status.driveInUse) return banner("", title.replace("being saved", "waiting for the machine"), "The stick saves this when the machine stops using the drive. Keep this page open until then.");
  return banner("", title, "Keep this page open and don't unplug the stick.", part > 0 && bar(part));
}

/** @returns A message about what is going on, or null */
export function makeBanner(status, conflict) {
  if (!status.storageOk) return banner("warn", "The stick can't read its " + status.storage, "Format an SD card as FAT32 on a PC, then restart the stick.");
  const own = changesBanner(status);
  if (own) return own;
  if (status.state === "updating") return banner("", "Updating the drive", "Don't unplug the stick. You can change files again when it's done.", status.progress.total > 0 && bar(status.progress.done / status.progress.total));
  if (conflict) return banner("warn", conflict.name + " was not copied from the server", conflict.text,
    h("button", { type: "button", onclick: conflict.keepBoth }, "Keep both"),
    h("button", { type: "button", onclick: conflict.useServer }, "Use the server's file"));
  if (status.state === "failed") return banner("warn", "The last update didn't work", status.message, tryAgain());
  if (status.state === "offline") return banner("warn", "The stick can't reach the server", "The files on the stick still work. It tries again by itself.", tryAgain());
  if (status.state === "removed" || status.state === "not_paired") return banner("warn", status.state === "removed" ? "The server doesn't know this stick anymore" : "This stick is not paired with a server",
    "The files on the stick still work.", h("a", { class: "button", href: "#settings" }, "Pair with a server"));
  return null;
}

const tryAgain = () => h("button", { type: "button", onclick: () => syncNow().then(() => toast("Trying again…"), (error) => toast(error.message)) }, "Try now");
