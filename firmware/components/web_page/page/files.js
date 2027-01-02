// The page with all files on the stick.
import { deletePath, getFiles, makeFolder, movePath, uploadFile } from "./api.js";
import { change, changeNow, isPending, listen, sendHeld } from "./changes.js";
import { makeBanner, makeTiles, isAlone } from "./cards.js";
import { formatSize, h, iconButton, toast } from "./dom.js";
import { makeFirmwareBanner } from "./firmware.js";
import { icon } from "./icons.js";
import { download, showDetails, thumbnail } from "./preview.js";
import { addSends, getSendQuestion, getSendText, onSend } from "./sends.js";
import { getSortText, makeSortButtons, sortItems } from "./sort.js";
import { buildTree, countFiles, folderOf, freePath, isInside, isTaken, join, nameOf, nameProblem } from "./tree.js";

const FILTERS = ["All files", "Synced with server", "Only on this stick"];
const phone = matchMedia("(max-width: 899px)");

let status;
let entries = null;     // all files and folders, or null before the first answer
let version = null;     // changes when something on the drive changed
let filter = FILTERS[0];
let search = "";
let selected = "";      // path of the open file
let editing = "";       // path of the file or folder that gets a new name
let menu = "";          // path of the file with an open "Move to" menu
let place = "list";     // where the new name or the menu is: in the "list" or the "preview"
let dragged = "";
const openFolders = new Set();
const closedFolders = new Set(); // closed by the user while searching
const waiting = new Set(); // paths that the stick doesn't have yet

// Parts of the page that change on their own.
const tiles = h("div", { class: "tiles" });
const messages = h("div", { class: "stack", hidden: true });
const top = h("div", { class: "stack" }, messages, tiles);
const list = h("div", { class: "card list" });
const aside = h("aside", { class: "card", "aria-label": "Preview" });
const tools = h("div", { class: "row tools" });
const sortButtons = makeSortButtons(() => drawFiles());
const filters = h("div", { class: "row", role: "group", "aria-label": "Show" });
const page = [top, h("div", { class: "columns" }, h("section", { class: "stack files", "aria-label": "Files" }, tools, filters, list), aside)];

/** @returns true if the stick is paired, so its files can go to the server */
const hasServer = () => !["alone", "not_paired", "pairing", "removed"].includes(status.state);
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
  [filter, search, editing, place] = [FILTERS[0], "", path, "list"];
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

/** Open the "Move to" menu of a file, or close it. */
function toggleMenu(path, where) {
  [menu, place] = [menu === path && place === where ? "" : path, where];
  drawFiles();
  document.querySelector(".menu")?.scrollIntoView({ block: "nearest" });
}

/**
 * Make the buttons to rename, move, delete, and put on the server.
 * @param where The buttons are in the "list" or the "preview"
 */
function makeChangeButtons({ path, name, folder }, where) {
  return [
    iconButton("rename", "Rename " + name, () => { sendHeld(); [editing, menu, place] = [path, "", where]; drawFiles(); }),
    !folder && iconButton("move", "Move " + name, () => toggleMenu(path, where)),
    sendButton({ path, name }),
    iconButton("delete", "Delete " + name, () => { menu = ""; remove(path); }, "bad"),
    menu === path && place === where && moveMenu(path),
  ];
}

/** @returns The buttons for a file. A file from the server can only be downloaded. */
const makeFileButtons = (file, changeable, where) => h("span", { class: "buttons" },
  iconButton("download", "Download " + file.name, () => download(file)),
  changeable && makeChangeButtons(file, where));

function uploadButton(text, folder, look) {
  return h("label", { class: "button upload " + look, title: text }, icon("upload"), look === "main" && text,
    h("input", { type: "file", multiple: true, "aria-label": text, onchange: (event) => { upload([...event.target.files], folder); event.target.value = ""; } }));
}

/** Open a file or folder with a click anywhere on its row, but not on its other buttons. */
function openOnClick(row, open) {
  row.onclick = (event) => {
    // A click can change the icon of a button, so closest() can't find the button anymore.
    // composedPath() still knows where the click was.
    if (event.composedPath().some((element) => element.matches?.(".buttons, .upload, form, .preview"))) return;
    menu = "";
    open();
    drawFiles();
  };
}

function folderRow(folder, depth, isOpen, amount) {
  const row = h("div", {}, h("div", { class: "item" }, editing === folder.path ? renameForm(folder.path) : [
    h("button", { type: "button", class: "open", "aria-expanded": String(isOpen) }, h("span", { class: "folder row" }, icon(isOpen ? "down" : "right", 16), icon("folder", 24)),
      h("span", {}, h("span", { title: folder.name }, folder.name), h("span", { class: "small" }, amount === 1 ? "1 file" : amount + " files"))),
    canChange() && [h("span", { class: "buttons" }, folder.own ? makeChangeButtons({ ...folder, folder: true }, "list") : sendButton(folder)), uploadButton("Upload to " + folder.name, folder.path, "icon")],
  ]));
  row.style.setProperty("--depth", depth);
  dropTarget(row, folder.path);
  openOnClick(row, () => {
    openFolders[isOpen ? "delete" : "add"](folder.path);
    closedFolders[isOpen ? "add" : "delete"](folder.path);
  });
  return row;
}

const canChangeFile = (file) => file.own && canChange() && !waiting.has(file.path) && !getSendText(file.path);

function fileRow(file, depth) {
  const isOpen = selected === file.path, isWaiting = waiting.has(file.path);
  const sendText = getSendText(file.path);
  const changeable = canChangeFile(file);
  const isRenaming = editing === file.path && place === "list";
  const note = isWaiting || sendText ? h("span", { class: "small waiting" }, `${formatSize(file.size)} · ${sendText || "Not saved yet"}`)
    : h("span", { class: file.own ? "small mine" : "small" }, isAlone(status) ? getSortText(file) : `${getSortText(file)} · ${file.own ? "Only on this stick" : "Synced with server"}`);
  const row = h("div", { class: isOpen ? "selected" : "" }, h("div", { class: "item" }, isRenaming ? renameForm(file.path) : [
    h("button", { type: "button", class: "open", "aria-expanded": String(isOpen) }, isWaiting ? h("span", { class: "thumb" }, icon("upload")) : thumbnail(file), h("span", {}, h("span", { title: file.name }, file.name), note)),
    !isWaiting && makeFileButtons(file, changeable && !phone.matches, "list"),
  ]));
  row.style.setProperty("--depth", depth);
  dropTarget(row, folderOf(file.path));
  openOnClick(row, () => {
    if (place === "preview" && selected !== file.path) editing = "";
    selected = isOpen && phone.matches ? "" : file.path;
  });
  if (changeable && !phone.matches && !isRenaming) makeDraggable(row, file);
  if (isOpen && phone.matches) row.append(getDetails(file));
  return row;
}

// The open file. It stays when the list or its buttons change, so that a playing preview goes on.
let shown = { key: "", buttonsKey: "" };

/** @returns A link that opens the file in the dashboard of the server */
function serverLink(file) {
  const address = `${status.server.replace(/\/+$/, "")}/#file/${status.hostname}/${encodeURIComponent(file.path)}`;
  return h("a", { class: "button", href: address, target: "_blank", rel: "noopener" }, "Open on Server", icon("external"));
}

function getDetails(file) {
  if (waiting.has(file.path)) return h("p", { class: "message" }, "The stick is still saving this file.");
  const changeable = canChangeFile(file);
  const where = phone.matches ? "list" : "preview"; // on a phone the preview is in the list
  const isRenaming = editing === file.path && where === "preview" && place === where;
  const key = [file.path, file.size, file.version, file.own].join("/");
  if (shown.key !== key) {
    const title = h("div"), buttons = h("div", { class: "row" });
    shown = { key, buttonsKey: "", title, buttons, element: showDetails(file, title, buttons) };
  }
  const buttonsKey = [changeable, hasServer(), status.server, status.hostname, where, isRenaming, menu === file.path && place === where].join("/");
  if (shown.buttonsKey !== buttonsKey) {
    shown.buttonsKey = buttonsKey;
    shown.title.hidden = phone.matches; // the list already shows the name
    shown.title.replaceChildren(isRenaming ? renameForm(file.path) : h("h2", {}, file.name));
    const link = !file.own && status.server && hasServer() && serverLink(file);
    shown.buttons.replaceChildren(makeFileButtons(file, changeable, where), ...(link ? [link] : []));
  }
  return shown.element;
}

const matches = (file) => (filter === FILTERS[0] || (filter === FILTERS[2]) === file.own) && file.name.toLowerCase().includes(search.trim().toLowerCase());

/** @returns The rows for a folder and everything in it */
function makeRows(folder, depth) {
  const isSearching = search.trim() !== "";
  const narrow = filter !== FILTERS[0] || isSearching;
  const rows = [];
  for (const inner of sortItems(folder.folders)) {
    const amount = narrow ? countMatches(inner) : countFiles(inner);
    if (narrow && !amount) continue;
    // A search opens the folders, to show what it found.
    const isOpen = isSearching ? !closedFolders.has(inner.path) : openFolders.has(inner.path);
    rows.push(folderRow(inner, depth, isOpen, amount));
    if (isOpen) rows.push(...makeRows(inner, depth + 1));
  }
  return [...rows, ...sortItems(folder.files).filter(matches).map((file) => fileRow(file, depth))];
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
  if (!phone.matches) aside.replaceChildren(file ? getDetails({ ...file, name: nameOf(file.path) }) : h("p", { class: "message" }, "Choose a file to see it here."));
}

function drawTools() {
  const input = h("input", { type: "search", "aria-label": "Search files", placeholder: "Search files", value: search, oninput: () => { search = input.value; closedFolders.clear(); drawFiles(); } });
  tools.replaceChildren(input, sortButtons, ...(entries && canChange() ? [h("button", { type: "button", onclick: addFolder }, "New folder"), uploadButton("Upload files", "", "main")] : []));
  filters.hidden = isAlone(status);
  filters.replaceChildren(...FILTERS.map((name) => h("button", { type: "button", class: "filter", "aria-pressed": String(filter === name), onclick: () => { filter = name; drawAll(); } }, name)));
}

/** Draw the tiles that changed. The others stay, so a link in them keeps the focus. */
function drawTiles() {
  const isSame = (a, b) => a.className === b.className && a.textContent === b.textContent;
  const next = makeTiles(status);
  while (tiles.children.length > next.length) tiles.lastChild.remove();
  next.forEach((tile, i) => {
    const old = tiles.children[i];
    if (!old) tiles.append(tile);
    else if (!isSame(old, tile)) old.replaceWith(tile);
  });
}

/** @returns The HTML of a message. Every icon has another id, so leave those out. */
const getHtml = (message) => message.outerHTML.replace(/icon-\d+/g, "");

let shownMessages = []; // the HTML of the messages on the page

/** Draw the messages, but only if they changed. So an open "What's new" stays open. */
function drawMessages() {
  const next = [makeFirmwareBanner(status, drawTop), makeBanner(status, findConflict(), getSendQuestion())].filter(Boolean);
  const html = next.map(getHtml);
  messages.hidden = !next.length;
  if (html.join() === shownMessages.join()) return;
  shownMessages = html;
  messages.replaceChildren(...next);
}

function drawTop() {
  drawTiles();
  drawMessages();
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
  const wasAlone = status && isAlone(status);
  status = newStatus;
  if (wasAlone !== isAlone(status)) [version, filter] = [null, FILTERS[0]]; // other files can be changed now
  if (view.firstChild !== page[0]) {
    view.replaceChildren(...page);
    drawAll();
  }
  drawTop();
  if ((couldChange !== canChange() || wasAlone !== isAlone(status)) && !editing) drawAll();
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
