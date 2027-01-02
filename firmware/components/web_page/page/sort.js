// The order of the files, and the buttons to change it.
import { formatSize, h, iconButton } from "./dom.js";
import { icon } from "./icons.js";

/**
 * Make a choice of orders. The chosen order is saved in the browser.
 * @param options For each name: the label, and the text for both directions
 * @param start The name and direction to start with
 */
export function makeSorting(key, options, start) {
  const sorting = { field: start.name, isUp: start.isUp, options };
  try {
    const [name, direction] = (localStorage.getItem(key) || "").split(" ");
    if (options[name]) [sorting.field, sorting.isUp] = [name, direction !== "down"];
  } catch {}
  /** Choose an order. Choosing the same one again turns the order around. */
  sorting.choose = (name) => {
    sorting.isUp = name === sorting.field ? !sorting.isUp : name === "name";
    sorting.field = name;
    try { localStorage.setItem(key, `${name} ${sorting.isUp ? "up" : "down"}`); } catch {}
  };
  return sorting;
}

const files = makeSorting("netstick-sort", {
  name: ["Name", "A to Z", "Z to A"],
  date: ["Date", "Oldest first", "Newest first"],
  size: ["Size", "Smallest first", "Largest first"],
}, { name: "name", isUp: true });

/** @returns The size of a folder and the date of its newest file, with everything inside it */
function measure(folder) {
  const parts = [...folder.files, ...folder.folders.map(measure)];
  return { size: parts.reduce((sum, part) => sum + part.size, 0), changed: Math.max(0, ...parts.map((part) => part.changed || 0)) };
}

const valueOf = (item) => {
  const { size, changed } = item.files ? measure(item) : item;
  return files.field === "size" ? size : changed || 0;
};

/**
 * Put files or folders in the chosen order. Items without a date come last.
 * @param items The files or folders, sorted by name
 */
export function sortItems(items) {
  if (files.field === "name") return files.isUp ? items : [...items].reverse();
  const values = new Map(items.map((item) => [item, valueOf(item)]));
  return [...items].sort((a, b) => {
    const [x, y] = [values.get(a), values.get(b)];
    if (files.field === "date" && (!x || !y)) return !x - !y;
    return files.isUp ? x - y : y - x;
  });
}

/** @returns The date of a file if the files are sorted by date, and otherwise its size */
export const getSortText = (file) =>
  files.field === "date" && file.changed ? new Date(file.changed * 1000).toLocaleDateString(undefined, { dateStyle: "medium" }) : formatSize(file.size);

/** Make the buttons for the order: a menu with the options, and an arrow that turns the order around. */
export function makeSortButtons(onchange, sorting = files) {
  const area = h("div", { class: "sort" });
  let isOpen = false;

  const choose = (name) => {
    sorting.choose(name);
    draw();
    onchange();
  };
  const show = (open) => {
    isOpen = open;
    draw();
    area.querySelector(open ? ".menu button" : "button").focus();
  };
  const choice = (name) => {
    const isChosen = name === sorting.field;
    return h("button", { type: "button", "aria-pressed": String(isChosen), onclick: () => { choose(name); area.querySelector(".menu [aria-pressed=true]").focus(); } },
      sorting.options[name][0], isChosen && h("span", { class: "small" }, sorting.options[name][sorting.isUp ? 1 : 2], icon(sorting.isUp ? "arrow-up" : "arrow-down")));
  };
  const draw = () => {
    const [label, up, down] = sorting.options[sorting.field];
    const title = `Sort by ${label.toLowerCase()}`;
    area.replaceChildren(
      h("button", { type: "button", title, "aria-label": title, "aria-expanded": String(isOpen), onclick: () => show(!isOpen) }, label, icon("down", 16)),
      iconButton(sorting.isUp ? "arrow-up" : "arrow-down", `${sorting.isUp ? up : down}. Turn the order around`, () => choose(sorting.field)));
    if (isOpen) area.append(h("div", { class: "menu", role: "group", "aria-label": "Sort by" }, h("p", { class: "small" }, "Sort by"), Object.keys(sorting.options).map(choice)));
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
