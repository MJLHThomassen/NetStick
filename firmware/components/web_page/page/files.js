// The page with all files on the stick.
import { deletePath, getFiles, makeFolder, movePath, uploadFile } from "./api.js";
import { change, changeNow, isPending, listen, sendHeld } from "./changes.js";
import { makeBanner, makeTiles } from "./cards.js";
import { formatSize, h, iconButton, toast } from "./dom.js";
import { icon } from "./icons.js";
import { showDetails, thumbnail } from "./preview.js";
import { addSends, getSendQuestion, getSendText, onSend } from "./sends.js";
import { buildTree, countFiles, folderOf, freePath, isInside, isTaken, join, nameOf, nameProblem } from "./tree.js";

const FILTERS = ["All files", "From the server", "Only on this stick"];
const phone = matchMedia("(max-width: 899px)");

let status;
let entries = null;     // all files and folders, or null before the first answer
let version = null;     // changes when something on the drive changed
let filter = FILTERS[0];
let search = "";
let selected = "";      // path of the open file
let editing = "";       // path of the file or folder that gets a new name
let menu = "";          // path of the file with an open "Move to" menu
let dragged = "";
const openFolders = new Set();
const closedFolders = new Set(); // closed by the user while searching
const waiting = new Set(); // paths that the stick doesn't have yet

// Parts of the page that change on their own.
const tiles = h("div", { class: "tiles" });
const top = h("div", { class: "stack" }, tiles);
const list = h("div", { class: "card list" });
const aside = h("aside", { class: "card", "aria-label": "Preview" });
const tools = h("div", { class: "row tools" });
const filters = h("div", { class: "row", role: "group", "aria-label": "Show" });
const hint = h("p", { class: "small" }, "Drag files from your computer onto a folder to put them on the stick. Drag a file in the list to move it.");
const page = [top, h("div", { class: "columns" }, h("section", { class: "stack files", "aria-label": "Files" }, tools, filters, list, hint), aside)];

/** @returns true if the stick is paired, so its files can go to the server */
const hasServer = () => !["not_paired", "pairing", "removed"].includes(status.state);
const canChange = () => status.storageOk && status.state !== "updating";

// ---- Changes

/** Change the list on the page first, and then the files on the stick. */
function edit(text, next, run) {
  const before = { entries, selected };
  entries = next;
  drawFiles();
  change(text, run, () => {
    ({ entries, selected } = before);
    drawFiles();
  });
}

function move(from, to, text) {
  const next = entries.map((entry) => (isInside(entry.path, from) ? { ...entry, path: to + entry.path.slice(from.length), oldPath: entry.oldPath || entry.path } : entry));
  if (isInside(selected, from)) selected = to + selected.slice(from.length);
  if (openFolders.has(from)) openFolders.add(to);
  edit(text, next, () => movePath(from, to));
}

function moveTo(path, folder) {
  menu = "";
  const to = join(folder, nameOf(path));
  if (to === path) return drawFiles();
  if (isTaken(entries, to)) {
    toast(`There is already a ${nameOf(path)} in ${folder || "Root"}.`);
    return drawFiles();
  }
  if (folder) openFolders.add(folder);
  move(path, to, `${nameOf(path)} moved to ${folder || "Root"}`);
}

function remove(path) {
  const next = entries.filter((entry) => !isInside(entry.path, path));
  edit(nameOf(path) + " deleted", next, () => deletePath(path));
}

function upload(files, folder) {
  sendHeld();
  for (const file of files) {
    const path = freePath(entries, join(folder, file.name));
    const problem = nameProblem(entries, path);
    if (problem) {
      toast(`${file.name}: ${problem}`);
      continue;
    }
    entries = [...entries, { path, size: file.size, own: true }];
    waiting.add(path);
    changeNow(async (onprogress) => {
      await uploadFile(path, file, onprogress);
      waiting.delete(path);
    });
  }
  if (folder) openFolders.add(folder);
  drawFiles();
}

function addFolder() {
  sendHeld();
  const path = freePath(entries, "New folder");
  entries = [...entries, { path, folder: true }];
  [filter, search, editing] = [FILTERS[0], "", path];
  changeNow(() => makeFolder(path));
  drawAll();
}

/** Get the file that the server couldn't copy, because the user has another file with that name. */
function findConflict() {
  const path = entries && status.conflicts.find((name) => entries.some((entry) => entry.own && entry.path.toLowerCase() === name.toLowerCase()));
  if (!path) return null;
  const mine = entries.find((entry) => entry.own && entry.path.toLowerCase() === path.toLowerCase()).path;
  return {
    name: nameOf(path),
    text: `${folderOf(path) ? "The folder " + folderOf(path) : "The stick"} already has a different file with this name. NetStick didn't put it there, so it left your file alone.`,
    keepBoth: () => {
      const free = freePath(entries, mine);
      move(mine, free, `Your file is now ${nameOf(free)}`);
      drawTop();
    },
    useServer: () => {
      edit(`Your ${nameOf(path)} is replaced`, entries.filter((entry) => entry.path !== mine), () => deletePath(mine));
      drawTop();
    },
  };
}

// ---- Drag and drop

/** Let files be dropped on an element. */
function dropTarget(element, folder) {
  const allowed = (event) => entries && canChange() && (dragged ? folderOf(dragged) !== folder : event.dataTransfer.types.includes("Files"));
  element.ondragover = (event) => {
    event.stopPropagation();
    if (!allowed(event)) return;
    event.preventDefault();
    element.classList.add("target");
  };
  element.ondragleave = (event) => {
    if (!element.contains(event.relatedTarget)) element.classList.remove("target");
  };
  element.ondrop = (event) => {
    event.stopPropagation();
    event.preventDefault();
    element.classList.remove("target");
    if (!allowed(event)) return;
    if (dragged) moveTo(dragged, folder);
    else upload(event.dataTransfer.files, folder);
  };
}

function makeDraggable(row, file) {
  row.draggable = true;
  row.ondragstart = (event) => {
    dragged = file.path;
    event.dataTransfer.setData("text/plain", file.name);
    event.dataTransfer.effectAllowed = "move";
    row.classList.add("dragged");
  };
  row.ondragend = () => {
    dragged = "";
    row.classList.remove("dragged");
  };
}

// ---- The list

function renameForm(path) {
  const oldName = nameOf(path);
  const problem = h("span", { class: "error", role: "alert" });
  const input = h("input", { "aria-label": "New name", value: oldName, autocomplete: "off", spellcheck: "false" });
  const stop = () => { editing = ""; drawFiles(); };
  const form = h("form", {
    onsubmit: (event) => {
      event.preventDefault();
      const name = input.value.trim(), to = join(folderOf(path), name);
      if (!name || name === oldName) return stop();
      problem.textContent = nameProblem(entries, to, path);
      if (problem.textContent) return;
      editing = "";
      move(path, to, "Renamed to " + name);
    },
    onkeydown: (event) => { if (event.key === "Escape") stop(); },
  }, input, iconButton("save", "Save", undefined, "good"), iconButton("cancel", "Cancel", stop), problem);
  form.querySelector("button").type = "submit";
  requestAnimationFrame(() => {
    input.focus();
    input.setSelectionRange(0, oldName.lastIndexOf(".") > 0 ? oldName.lastIndexOf(".") : oldName.length);
  });
  return form;
}

function moveMenu(path) {
  const folders = [];
  const collect = (folder) => {
    folders.push(folder.path);
    folder.folders.forEach(collect);
  };
  collect(buildTree(entries));
  return h("div", { class: "menu", role: "group", "aria-label": "Move to" }, h("p", { class: "small" }, "Move to"),
    folders.filter((folder) => folder !== folderOf(path)).map((folder) =>
      h("button", { type: "button", onclick: () => moveTo(path, folder) }, h("span", { class: "folder" }, icon("folder", 24)), folder || "Root")));
}

const hasOwnFiles = (path) => entries.some((entry) => !entry.folder && entry.own && isInside(entry.path, path));

/** Put a file, or all files in a folder, on the server. After that they are files from the server. */
function send(path) {
  sendHeld();
  addSends(entries.filter((entry) => !entry.folder && entry.own && isInside(entry.path, path)).map((entry) => entry.path));
}

const canSend = (path) => hasServer() && hasOwnFiles(path);

function sendButton({ path, name }) {
  return canSend(path) && canChange() && iconButton("send", `Put ${name} on the server`, () => { menu = ""; send(path); });
}

/** @returns The buttons to rename, move, delete, and put on the server */
function makeButtons({ path, name }, isFile) {
  return h("span", { class: "buttons" },
    iconButton("rename", "Rename " + name, () => { sendHeld(); [editing, menu] = [path, ""]; drawFiles(); }),
    isFile && iconButton("move", "Move " + name, () => { menu = menu === path ? "" : path; drawFiles(); document.querySelector(".menu")?.scrollIntoView({ block: "nearest" }); }),
    !(isFile && phone.matches) && sendButton({ path, name }), // on a phone it is a button with text
    iconButton("delete", "Delete " + name, () => { menu = ""; remove(path); }, "bad"),
    menu === path && moveMenu(path));
}

function uploadButton(text, folder, look) {
  return h("label", { class: "button upload " + look, title: text }, icon("upload"), look === "main" && text,
    h("input", { type: "file", multiple: true, "aria-label": text, onchange: (event) => { upload([...event.target.files], folder); event.target.value = ""; } }));
}

/** Open a file or folder with a click anywhere on its row, but not on its other buttons. */
function openOnClick(row, open) {
  row.onclick = (event) => {
    if (event.target.closest(".buttons, .upload, form, .preview")) return;
    menu = "";
    open();
    drawFiles();
  };
}

function folderRow(folder, depth, isOpen, amount) {
  const row = h("div", {}, h("div", { class: "item" }, editing === folder.path ? renameForm(folder.path) : [
    h("button", { type: "button", class: "open", "aria-expanded": String(isOpen) }, h("span", { class: "folder row" }, icon(isOpen ? "down" : "right", 16), icon("folder", 24)),
      h("span", {}, h("span", { title: folder.name }, folder.name), h("span", { class: "small" }, amount === 1 ? "1 file" : amount + " files"))),
    canChange() && [folder.own ? makeButtons(folder, false) : sendButton(folder), uploadButton("Upload to " + folder.name, folder.path, "icon")],
  ]));
  row.style.setProperty("--depth", depth);
  dropTarget(row, folder.path);
  openOnClick(row, () => {
    openFolders[isOpen ? "delete" : "add"](folder.path);
    closedFolders[isOpen ? "add" : "delete"](folder.path);
  });
  return row;
}

function fileRow(file, depth) {
  const isOpen = selected === file.path, isWaiting = waiting.has(file.path);
  const sendText = getSendText(file.path);
  const changeable = file.own && canChange() && !isWaiting && !sendText;
  const note = isWaiting || sendText ? h("span", { class: "small waiting" }, `${formatSize(file.size)} · ${sendText || "Not saved yet"}`)
    : h("span", { class: file.own ? "small mine" : "small" }, `${formatSize(file.size)} · ${file.own ? "Only on this stick" : "From the server"}`);
  const row = h("div", { class: isOpen ? "selected" : "" }, h("div", { class: "item" }, editing === file.path ? renameForm(file.path) : [
    h("button", { type: "button", class: "open", "aria-expanded": String(isOpen) }, isWaiting ? h("span", { class: "thumb" }, icon("upload")) : thumbnail(file), h("span", {}, h("span", { title: file.name }, file.name), note)),
    changeable && !phone.matches && makeButtons(file, true),
  ]));
  row.style.setProperty("--depth", depth);
  dropTarget(row, folderOf(file.path));
  openOnClick(row, () => { selected = isOpen && phone.matches ? "" : file.path; });
  if (changeable && !phone.matches && editing !== file.path) makeDraggable(row, file);
  if (isOpen && phone.matches) row.append(getDetails(file, changeable));
  return row;
}

let shown = { key: "" }; // so that a playing preview goes on when the list changes

function getDetails(file, changeable) {
  if (waiting.has(file.path)) return h("p", { class: "message" }, "The stick is still saving this file.");
  const key = [file.path, file.size, file.version, file.own, changeable, hasServer(), phone.matches, menu === file.path].join("/");
  if (shown.key !== key) {
    shown = { key, element: showDetails(file, status.server, changeable && [
      canSend(file.path) && h("button", { type: "button", onclick: () => send(file.path) }, "Put on the server"),
      phone.matches && makeButtons(file, true),
    ]) };
    if (phone.matches) shown.element.querySelector("h2").hidden = true;
  }
  return shown.element;
}

const matches = (file) => (filter === FILTERS[0] || (filter === FILTERS[2]) === file.own) && file.name.toLowerCase().includes(search.trim().toLowerCase());

/** @returns The rows for a folder and everything in it */
function makeRows(folder, depth) {
  const isSearching = search.trim() !== "";
  const narrow = filter !== FILTERS[0] || isSearching;
  const rows = [];
  for (const inner of folder.folders) {
    const amount = narrow ? countMatches(inner) : countFiles(inner);
    if (narrow && !amount) continue;
    // A search opens the folders, to show what it found.
    const isOpen = isSearching ? !closedFolders.has(inner.path) : openFolders.has(inner.path);
    rows.push(folderRow(inner, depth, isOpen, amount));
    if (isOpen) rows.push(...makeRows(inner, depth + 1));
  }
  return [...rows, ...folder.files.filter(matches).map((file) => fileRow(file, depth))];
}

const countMatches = (folder) => folder.files.filter(matches).length + folder.folders.reduce((sum, inner) => sum + countMatches(inner), 0);

/** @returns What the list shows if there is nothing in it */
function emptyList() {
  if (entries.length) return h("p", { class: "message" }, "No files found.");
  return h("p", { class: "empty" }, icon("folder", 48), "There are no files on this stick yet." + (canChange() ? " Drop files here or click Upload files." : ""));
}

function drawFiles() {
  if (!entries) {
    list.replaceChildren(h("p", { class: "message" }, status.storageOk ? "Loading the files…" : "The files can't be shown now."));
    aside.hidden = true;
    return;
  }
  const rows = makeRows(buildTree(entries), 0);
  list.replaceChildren(...(rows.length ? rows : [emptyList()]));
  const file = entries.find((entry) => entry.path === selected && !entry.folder);
  aside.hidden = phone.matches;
  if (!phone.matches) aside.replaceChildren(file ? getDetails({ ...file, name: nameOf(file.path) }, file.own) : h("p", { class: "message" }, "Choose a file to see it here."));
}

function drawTools() {
  const input = h("input", { type: "search", "aria-label": "Search files", placeholder: "Search files", value: search, oninput: () => { search = input.value; closedFolders.clear(); drawFiles(); } });
  tools.replaceChildren(input, ...(entries && canChange() ? [h("button", { type: "button", onclick: addFolder }, "New folder"), uploadButton("Upload files", "", "main")] : []));
  filters.replaceChildren(...FILTERS.map((name) => h("button", { type: "button", class: "filter", "aria-pressed": String(filter === name), onclick: () => { filter = name; drawAll(); } }, name)));
  hint.hidden = !canChange() || matchMedia("(pointer: coarse)").matches;
}

/** Draw the tiles that changed. The others stay, so a link in them keeps the focus. */
function drawTiles() {
  const isSame = (a, b) => a.className === b.className && a.textContent === b.textContent;
  makeTiles(status).forEach((tile, i) => {
    const old = tiles.children[i];
    if (!old) tiles.append(tile);
    else if (!isSame(old, tile)) old.replaceWith(tile);
  });
}

function drawTop() {
  drawTiles();
  while (tiles.nextSibling) tiles.nextSibling.remove();
  const message = makeBanner(status, findConflict(), getSendQuestion());
  if (message) top.append(message);
}

function drawAll() {
  drawTop();
  drawTools();
  drawFiles();
}

// ---- Loading

async function loadFiles() {
  const asked = status.filesVersion;
  try {
    const answer = await getFiles();
    if (isPending()) return; // the page is ahead of the stick
    entries = answer;
    version = asked;
    waiting.clear();
  } catch (error) {
    if (!error.busy && !(error instanceof TypeError)) throw error;
    return; // try again with the next status
  }
  if (!editing) drawAll();
}

let loading = false;

/** Show the files, and get them again if something on the drive changed. */
export async function updateFiles(view, newStatus) {
  const couldChange = status && canChange();
  status = newStatus;
  if (view.firstChild !== page[0]) {
    view.replaceChildren(...page);
    drawAll();
  }
  drawTop();
  if (couldChange !== canChange() && !editing) drawAll();
  if (status.filesVersion === version || loading || isPending() || !status.storageOk) return;
  loading = true;
  try {
    await loadFiles();
  } finally {
    loading = false;
  }
}

/** Forget the files, for example when the stick doesn't give access anymore. */
export function clearFiles() {
  [entries, version, selected, editing] = [null, null, "", ""];
}

/** Get the files from the stick again after a change that failed. Nothing can be changed until then. */
function reload() {
  [entries, version, editing, menu] = [null, null, "", ""];
  drawAll();
}

listen(() => { if (top.isConnected) drawTop(); }, () => { version = null; }, reload);
onSend(() => {
  if (top.isConnected) drawTop();
  if (entries && !editing) drawFiles();
});
phone.onchange = () => { if (entries) drawAll(); };
dropTarget(list, "");
document.addEventListener("click", (event) => {
  if (menu && !event.target.closest(".buttons") && event.target.isConnected) { menu = ""; drawFiles(); }
});
