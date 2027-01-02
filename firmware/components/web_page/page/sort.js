// The order of the files, and the buttons to change it.
import { formatSize, h, iconButton } from "./dom.js";
import { icon } from "./icons.js";

const KEY = "netstick-sort";
const FIELDS = {
  name: ["Name", "A to Z", "Z to A"],
  date: ["Date", "Oldest first", "Newest first"],
  size: ["Size", "Smallest first", "Largest first"],
};

let field = "name";
let isUp = true;
try {
  const [name, direction] = (localStorage.getItem(KEY) || "").split(" ");
  if (FIELDS[name]) [field, isUp] = [name, direction !== "down"];
} catch {}

/** @returns The size of a folder and the date of its newest file, with everything inside it */
function measure(folder) {
  const parts = [...folder.files, ...folder.folders.map(measure)];
  return { size: parts.reduce((sum, part) => sum + part.size, 0), changed: Math.max(0, ...parts.map((part) => part.changed || 0)) };
}

const valueOf = (item) => {
  const { size, changed } = item.files ? measure(item) : item;
  return field === "size" ? size : changed || 0;
};

/**
 * Put files or folders in the chosen order. Items without a date come last.
 * @param items The files or folders, sorted by name
 */
export function sortItems(items) {
  if (field === "name") return isUp ? items : [...items].reverse();
  const values = new Map(items.map((item) => [item, valueOf(item)]));
  return [...items].sort((a, b) => {
    const [x, y] = [values.get(a), values.get(b)];
    if (field === "date" && (!x || !y)) return !x - !y;
    return isUp ? x - y : y - x;
  });
}

/** @returns The date of a file if the files are sorted by date, and otherwise its size */
export const getSortText = (file) =>
  field === "date" && file.changed ? new Date(file.changed * 1000).toLocaleDateString(undefined, { dateStyle: "medium" }) : formatSize(file.size);

/** Make the buttons for the order: a menu with name, date and size, and an arrow that turns the order around. */
export function makeSortButtons(onchange) {
  const area = h("div", { class: "sort" });
  let isOpen = false;

  const choose = (name) => {
    [field, isUp] = name === field ? [field, !isUp] : [name, name === "name"];
    try { localStorage.setItem(KEY, `${field} ${isUp ? "up" : "down"}`); } catch {}
    draw();
    onchange();
  };
  const show = (open) => {
    isOpen = open;
    draw();
    area.querySelector(open ? ".menu button" : "button").focus();
  };
  const choice = (name) => {
    const isChosen = name === field;
    return h("button", { type: "button", "aria-pressed": String(isChosen), onclick: () => { choose(name); area.querySelector(".menu [aria-pressed=true]").focus(); } },
      FIELDS[name][0], isChosen && h("span", { class: "small" }, FIELDS[name][isUp ? 1 : 2], icon(isUp ? "arrow-up" : "arrow-down")));
  };
  const draw = () => {
    const [label, up, down] = FIELDS[field];
    const title = `Sort by ${label.toLowerCase()}`;
    area.replaceChildren(
      h("button", { type: "button", title, "aria-label": title, "aria-expanded": String(isOpen), onclick: () => show(!isOpen) }, label, icon("down", 16)),
      iconButton(isUp ? "arrow-up" : "arrow-down", `${isUp ? up : down}. Turn the order around`, () => choose(field)));
    if (isOpen) area.append(h("div", { class: "menu", role: "group", "aria-label": "Sort by" }, h("p", { class: "small" }, "Sort by"), Object.keys(FIELDS).map(choice)));
  };

  area.onkeydown = (event) => { if (event.key === "Escape" && isOpen) show(false); };
  document.addEventListener("pointerdown", (event) => {
    if (!isOpen || area.contains(event.target)) return;
    isOpen = false;
    draw();
  });
  draw();
  return area;
}
