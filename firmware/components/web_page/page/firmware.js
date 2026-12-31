// Asks the user to install new firmware, and shows how far the update is.
import { checkFirmware, getFirmware, updateFirmware } from "./api.js";
import { banner, makeVersionCard } from "./cards.js";
import { bar, h, toast } from "./dom.js";
import { icon } from "./icons.js";

const KEY = "netstick-skipped-firmware";
let isChecked = false;
let notes = [];           // what is new, as { version, text }
let notesVersion = "";    // the version that the notes are for
let startedVersion = "";  // the stick doesn't have this click yet
let skipped = "";         // the version where the user chose "Not now"
try { skipped = localStorage.getItem(KEY) || ""; } catch {}

/** Let the stick look for new firmware, one time after the page opens. */
export async function loadFirmware(status) {
  if (!isChecked) {
    isChecked = true;
    checkFirmware().catch(() => {});
  }
  if (!canUpdate(status) || notesVersion === status.update.version) return;
  try {
    const answer = await getFirmware();
    [notes, notesVersion] = [answer.notes, answer.version];
  } catch {} // try again with the next status
}

/** @returns true if the user can install new firmware now */
export const canUpdate = (status) => status.update?.state === "available" && startedVersion !== status.update.version;

/** Start the update that the user sees. */
export async function startUpdate(status, onchange) {
  startedVersion = status.update.version;
  onchange();
  try {
    await updateFirmware(startedVersion);
  } catch (error) {
    toast(error instanceof TypeError ? "The stick doesn't answer." : error.message);
  }
  startedVersion = "";
}

/** @returns For example "Copying 0.9.6, 43%", or "" if the stick has the newest firmware */
export function getUpdateText({ update }) {
  if (!update || update.state === "none") return "";
  const { state, version, part } = update;
  if (state === "copying") return `Copying ${version}, ${Math.floor(part * 100)}%`;
  if (state === "waiting") return `${version} is ready. It waits for the machine`;
  if (state === "installing") return `Installing ${version}`;
  return startedVersion || state === "starting" ? `Getting ${version}` : `${version} is available`;
}

function skip(version, onchange) {
  skipped = version;
  try { localStorage.setItem(KEY, version); } catch {}
  onchange();
}

/** @returns The list of changes, closed at first */
function makeNotes(version) {
  if (notesVersion !== version || !notes.length) return null;
  return h("details", {}, h("summary", {}, "What's new"), notes.map((note) =>
    [notes.length > 1 && h("strong", {}, note.version), h("p", { class: "notes" }, note.text)]));
}

/**
 * Make the message about new firmware.
 * @param onchange Is called after a click on a button
 * @returns The message, or null if there is nothing to show
 */
export function makeFirmwareBanner(status, onchange) {
  const { state, version, part, message } = status.update || { state: "none" };
  if (state === "none") return null;
  if (state === "copying") return banner("is-warn", `Copying firmware ${version}, ${Math.floor(part * 100)}%`, "Your machine can keep using the drive.", bar(part));
  if (state === "waiting") return banner("is-warn", `Firmware ${version} is ready`, "The stick restarts when the machine hasn't used the drive for 1 minute.");
  if (state === "installing") return banner("is-warn", `Installing firmware ${version}`, "Don't unplug the stick. This takes a few minutes.");
  if (!canUpdate(status)) return banner("is-warn", `Getting firmware ${version}`, "The server gets it first. This can take a minute.");
  if (skipped === version) return null;
  const update = h("button", { type: "button", class: "main", onclick: () => startUpdate(status, onchange) }, message ? "Try again" : "Update");
  const later = h("button", { type: "button", onclick: () => skip(version, onchange) }, "Not now");
  if (message) return banner("is-bad", `Firmware ${version} was not installed`, message, update, later);
  const box = banner("is-new", `Firmware ${version} is available`, makeNotes(version), update, later);
  box.querySelector("svg").replaceWith(icon("download", 24));
  return box;
}

/** @returns A box with the new firmware and a button to install it, or null if there is none */
export function makeUpdateCard(status, onchange) {
  if (!getUpdateText(status)) return null;
  const changes = notes.flatMap((note) => note.text.split("\n").map((line) => line.replace(/^- /, "")));
  const card = makeVersionCard(status.update.version, canUpdate(status) ? "Not on your stick yet" : getUpdateText(status), changes,
    canUpdate(status) && h("button", { type: "button", class: "main", onclick: () => startUpdate(status, onchange) }, "Update"));
  card.classList.add("is-new");
  return card;
}
