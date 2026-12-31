// Small helpers to build the page.

import { icon } from "./icons.js";

/**
 * Make an element.
 * @param props Properties, attributes, and events like onclick
 * @returns The new element
 */
export function h(tag, props = {}, ...children) {
  const element = document.createElement(tag);
  for (const [key, value] of Object.entries(props)) {
    if (value === undefined || value === false) continue;
    if (key === "class") element.className = value;
    else if (key.startsWith("on")) element[key] = value;
    else element.setAttribute(key, value === true ? "" : value);
  }
  element.append(...children.flat(Infinity).filter((child) => child !== null && child !== undefined && child !== false));
  return element;
}

export const iconButton = (name, label, onclick, look = "") =>
  h("button", { type: "button", class: "icon " + look, title: label, "aria-label": label, onclick }, icon(name));

/** @returns A bar that is filled for a part, from 0 to 1 */
export function bar(part) {
  const inner = h("i");
  inner.style.width = part * 100 + "%";
  return h("div", { class: "bar" }, inner);
}

/** @returns A text field or list with a label above it */
export const field = (label, input) => h("label", { class: "field" }, label, input);

/** @returns For example "1.8 GB". The server and the screen of the stick write sizes the same way. */
export function formatSize(bytes) {
  const units = ["B", "KB", "MB", "GB"];
  let unit = 0;
  for (; bytes >= 1024 && unit < 3; unit++) bytes /= 1024;
  return bytes.toFixed(unit > 0 && bytes < 10 ? 1 : 0) + " " + units[unit];
}

const count = (number, word) => `${number} ${word}${number === 1 ? "" : "s"}`;

/** @returns For example "-58 dBm, good" */
export function formatSignal(rssi) {
  if (!rssi) return "Unknown";
  return `${rssi} dBm, ` + ["weak", "fair", "good"][getSignalArcs(rssi) - 1];
}

/** @returns The arcs in the Wi-Fi icon, from 1 (weak) to 3 (good). The screen of the stick uses the same limits. */
export const getSignalArcs = (rssi) => (rssi >= -60 ? 3 : rssi >= -72 ? 2 : 1);

/** @returns For example "3 days, 4 hours" */
export function formatTime(seconds) {
  const minutes = Math.floor(seconds / 60), hours = Math.floor(minutes / 60), days = Math.floor(hours / 24);
  if (days) return `${count(days, "day")}, ${count(hours % 24, "hour")}`;
  if (hours) return `${count(hours, "hour")}, ${count(minutes % 60, "minute")}`;
  return minutes ? count(minutes, "minute") : "less than a minute";
}

let hideTimer;

/** Show a message at the bottom, with an Undo button if there is an undo function. */
export function toast(text, undo) {
  const box = document.getElementById("toast");
  box.replaceChildren(h("span", {}, text));
  if (undo) box.append(h("button", { type: "button", onclick: () => { hideToast(); undo(); } }, "Undo"));
  box.hidden = false;
  clearTimeout(hideTimer);
  hideTimer = setTimeout(hideToast, undo ? 60000 : 6000);
}

export function hideToast() {
  document.getElementById("toast").hidden = true;
}
