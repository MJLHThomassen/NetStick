// Small helpers to build the page.

const PATHS = {
  pencil: "M4 20h4L19 9l-4-4L4 16zM13 7l4 4",
  move: "M3 18V6a1 1 0 0 1 1-1h5l2 2h8a1 1 0 0 1 1 1v3M3 18a1 1 0 0 0 1 1h6M13 17h8M18 14l3 3-3 3",
  trash: "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v5M14 11v5",
  upload: "M12 16V4M7 9l5-5 5 5M4 20h16",
  check: "M5 12l5 5 9-10",
  cross: "M6 6l12 12M18 6L6 18",
  right: "M9 5l7 7-7 7",
  down: "M5 9l7 7 7-7",
};
const FILLED = {
  folder: "M3 6a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z",
  play: "M7 4.5v15l13-7.5z",
  pause: "M6 5h4v14H6zM14 5h4v14h-4z",
};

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

/** @returns An SVG icon */
export function icon(name, size = 20) {
  const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  const path = document.createElementNS("http://www.w3.org/2000/svg", "path");
  const look = FILLED[name]
    ? { fill: "currentColor" }
    : { fill: "none", stroke: "currentColor", "stroke-width": 2, "stroke-linecap": "round", "stroke-linejoin": "round" };
  for (const [key, value] of Object.entries({ viewBox: "0 0 24 24", width: size, height: size, "aria-hidden": true, ...look })) {
    svg.setAttribute(key, value);
  }
  path.setAttribute("d", FILLED[name] || PATHS[name]);
  svg.append(path);
  return svg;
}

export const iconButton = (name, label, onclick, look = "") =>
  h("button", { type: "button", class: "icon " + look, title: label, "aria-label": label, onclick }, icon(name));

/** @returns A text field or list with a label above it */
export const field = (label, input) => h("label", { class: "field" }, label, input);

export function formatSize(bytes) {
  const units = ["B", "KB", "MB", "GB"];
  let unit = 0;
  for (; bytes >= 1024 && unit < 3; unit++) bytes /= 1024;
  return bytes.toFixed(unit === 3 || (unit > 0 && bytes < 10) ? 1 : 0) + " " + units[unit];
}

const count = (number, word) => `${number} ${word}${number === 1 ? "" : "s"}`;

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
