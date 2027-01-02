// Starts the page. It asks the stick for its status every 2 seconds and shows the right screen.
import { askAccess, getStatus } from "./api.js";
import { updateChangelog } from "./changelog.js";
import { h, toast } from "./dom.js";
import { getUpdateText, loadFirmware } from "./firmware.js";
import { clearFiles, updateFiles } from "./files.js";
import { closeLogs, updateLogs } from "./logs.js";
import { isRestarting } from "./restart.js";
import { updateSends } from "./sends.js";
import { updateSettings } from "./settings.js";
import { showLocked, showPairing, showSetup } from "./setup.js";
import "./menu.js";
import "./theme.js";

const REFRESH_TIME = 2000;
const view = document.getElementById("view");
const tabs = document.getElementById("tabs");
let screen = "";
let isGone = false;

/** Show a screen that doesn't change, unless it is already there. */
function showOnce(name, show, ...args) {
  if (screen === name) return;
  screen = name;
  show(view, ...args);
}

/** @returns The name of the screen for this status */
function chooseScreen(status) {
  if (status.setup) return "setup";
  if (!status.access) return status.mayPair && status.state === "not_paired" ? "pairing" : "locked";
  return ["#settings", "#changelog", "#logs"].includes(location.hash) ? location.hash.slice(1) : "files";
}

/** Show the version in the top bar. It is purple if there is new firmware. */
function showVersion(status, name) {
  const link = document.getElementById("version");
  const isNew = getUpdateText(status) !== ""; // without access, the stick doesn't tell this
  link.hidden = tabs.hidden;
  link.textContent = status.firmware;
  link.title = `Version ${status.firmware}, ` + (isNew ? "there is a newer version" : "see what's new");
  link.className = isNew ? "is-new" : "";
  link.toggleAttribute("aria-current", name === "changelog");
}

async function showStatus(status) {
  const name = chooseScreen(status);
  if (name !== "logs") closeLogs();
  document.title = document.getElementById("name").textContent = status.name || "NetStick";
  tabs.hidden = !status.access || status.setup;
  showVersion(status, name);
  for (const tab of tabs.children) tab.toggleAttribute("aria-current", tab.hash === "#" + name);
  if (name === "setup") showOnce(name, showSetup, status);
  else if (name === "pairing") {
    showOnce(name, showPairing, status);
    if (await askAccess()) return refresh();
  } else if (name === "locked") {
    clearFiles();
    if (await askAccess()) return refresh(); // before the text about the button, because a code can give access
    showOnce(name, showLocked);
  } else {
    screen = name;
    if (name === "settings") updateSettings(view, status);
    else if (name === "changelog") await updateChangelog(view, status);
    else if (name === "logs") await updateLogs(view, status);
    else await updateFiles(view, status);
    await updateSends(status);
    await loadFirmware(status);
  }
}

async function refresh() {
  if (isRestarting()) return;
  try {
    await showStatus(await getStatus());
    if (isGone) toast("The stick is back.");
    isGone = false;
  } catch (error) {
    closeLogs();
    if (!(error instanceof TypeError)) console.error(error);
    if (!screen) view.replaceChildren(h("p", { class: "message" }, "The stick doesn't answer. Check if it has power and if you are on the same network."));
    else if (!isGone && error instanceof TypeError) toast("The stick doesn't answer.");
    isGone = isGone || error instanceof TypeError;
  }
}

async function run() {
  await refresh();
  setTimeout(run, REFRESH_TIME);
}

addEventListener("hashchange", refresh);
run();
