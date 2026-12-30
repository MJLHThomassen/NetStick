import { canPreview, openPreview } from "./previews.js";

const $ = (id) => document.getElementById(id);

/** Create an HTML element. Text is escaped, so it is safe to use file names. */
function el(tag, props = {}, ...children) {
  const node = document.createElement(tag);
  for (const [key, value] of Object.entries(props)) {
    if (key === "class") node.className = value;
    else if (key.startsWith("aria-")) node.setAttribute(key, value);
    else if (key === "data") Object.assign(node.dataset, value);
    else if (value !== undefined) node[key] = value;
  }
  node.append(...children.flat().filter((child) => child !== null && child !== undefined && child !== false));
  return node;
}
const button = (text, onclick, cls = "") => el("button", { type: "button", class: cls, onclick }, text);

const FOLDER_ICON =
  '<svg width="26" height="26" viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M3 6a2 2 0 0 1 2-2h4l2 2h8a2 2 0 0 1 2 2v10a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/></svg>';
const ICONS = {
  rename: "M4 20h4L19 9l-4-4L4 16zM13 7l4 4",
  move: "M3 18V6a1 1 0 0 1 1-1h5l2 2h8a1 1 0 0 1 1 1v3M3 18a1 1 0 0 0 1 1h6M13 17h8M18 14l3 3-3 3",
  delete: "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v5M14 11v5",
  save: "M5 12l5 5 9-10",
  cancel: "M6 6l12 12M18 6L6 18",
};

function folderIcon() {
  const icon = el("span", { class: "folder-icon" });
  icon.innerHTML = FOLDER_ICON;
  return icon;
}

function fileIcon() {
  const icon = el("span", { class: "file-icon" });
  icon.innerHTML = '<svg width="22" height="22" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linejoin="round" aria-hidden="true"><path d="M6 3h8l5 5v13H6zM14 3v5h5"/></svg>';
  return icon;
}

function iconButton(icon, label, onclick, props = {}) {
  const node = el("button", { type: "button", class: `icon ${icon}`, title: label, "aria-label": label, onclick, ...props });
  node.innerHTML = `<svg width="20" height="20" viewBox="0 0 24 24" aria-hidden="true"><path d="${ICONS[icon]}"/></svg>`;
  return node;
}

function formatBytes(bytes) {
  if (bytes < 1024) return `${bytes} B`;
  const units = ["KB", "MB", "GB", "TB"];
  let i = -1;
  do { bytes /= 1024; i++; } while (bytes >= 1024 && i < units.length - 1);
  return `${bytes.toFixed(bytes < 10 ? 1 : 0)} ${units[i]}`;
}

function ago(time) {
  const seconds = Math.max(0, (Date.now() - time) / 1000);
  if (seconds < 90) return "just now";
  if (seconds < 3600) return `${Math.round(seconds / 60)} minutes ago`;
  if (seconds < 86400) return `${count(Math.round(seconds / 3600), "hour")} ago`;
  return `${count(Math.round(seconds / 86400), "day")} ago`;
}

const count = (n, word) => `${n} ${word}${n === 1 ? "" : "s"}`;

let toastTimer;
/** Show a message. With `undo` it also has an undo button. */
function toast(text, undo) {
  const node = $("toast");
  // A dialog blocks everything outside it, so show the message inside the dialog.
  (document.querySelector("dialog[open]") ?? document.body).append(node);
  node.replaceChildren(el("span", {}, text), ...(undo ? [button("Undo", () => { hideToast(); undo(); })] : []));
  node.classList.add("shown");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(hideToast, undo ? 10000 : 4000);
}

function hideToast() {
  clearTimeout(toastTimer);
  $("toast").classList.remove("shown");
}

// Server

async function api(method, path, body) {
  let response;
  try {
    response = await fetch(path, {
      method,
      headers: { "X-NetStick": "1", ...(body ? { "Content-Type": "application/json" } : {}) },
      body: body ? JSON.stringify(body) : undefined,
    });
  } catch {
    throw new Error("Can't reach the server.");
  }
  const answer = response.status === 204 ? null : await response.json().catch(() => null);
  if (response.status === 401 && path !== "/api/login") {
    closeDialogs();
    showSignIn(false);
  }
  if (!response.ok) throw new Error(answer?.error ?? `The server answered ${response.status}.`);
  return answer;
}

// State

let library = { folders: [], files: [], maxUploadBytes: 0 };
let sticks = [];
let signedIn = false;

const folderById = (id) => library.folders.find((folder) => folder.id === id);
const byName = (a, b) => a.name.localeCompare(b.name, undefined, { numeric: true, sensitivity: "base" });
const foldersIn = (id) => library.folders.filter((folder) => folder.parentId === id).sort(byName);
const filesIn = (id) => library.files.filter((file) => file.folderId === id).sort(byName);

/** Get all folders from the top of the library to this folder. */
function pathTo(id) {
  const path = [];
  for (let folder = folderById(id); folder; folder = folderById(folder.parentId)) path.unshift(folder);
  return path;
}
const pathText = (id) => pathTo(id).map((folder) => folder.name).join(" / ");

async function refresh() {
  [library, sticks] = await Promise.all([api("GET", "/api/library"), api("GET", "/api/sticks")]);
  render();
}

/**
 * Run an action, refresh the page and show a message. `undo` is an action too.
 * @returns True if the action succeeded
 */
async function act(work, done, undo) {
  try {
    await work();
    await refresh();
    if (done) toast(done, undo && (() => act(undo)));
    return true;
  } catch (error) {
    toast(error.message);
    return false;
  }
}

// Dialogs

function closeDialogs() {
  for (const dialog of document.querySelectorAll("dialog")) dialog.close();
}

function openDialog(title, ...content) {
  const dialog = el("dialog", { "aria-label": title },
    el("div", { class: "stack" }, title && el("h2", {}, title), ...content.filter(Boolean)));
  dialog.addEventListener("close", () => {
    if (dialog.contains($("toast"))) document.body.append($("toast"));
    dialog.remove();
  });
  // Close when clicking outside the dialog. Uses mousedown, because selecting text can end outside it.
  dialog.addEventListener("mousedown", (event) => {
    if (event.target !== dialog) return;
    const box = dialog.getBoundingClientRect();
    const inside = event.clientX >= box.left && event.clientX <= box.right && event.clientY >= box.top && event.clientY <= box.bottom;
    if (!inside) dialog.close();
  });
  document.body.append(dialog);
  dialog.showModal();
  return dialog;
}

/** Open a dialog with input fields. It stays open if `submit` throws an error. */
function formDialog(title, fields, action, submit) {
  const problem = el("p", { class: "error", role: "alert" });
  const save = el("button", { class: "primary" }, action);
  const inputs = {};
  const form = el("form", { class: "stack" },
    fields.map(({ key, label, hint, ...props }) => {
      inputs[key] = el("input", props);
      return el("label", { class: "field" }, label, inputs[key], hint && el("span", {}, hint));
    }),
    problem,
    el("div", { class: "row" }, el("span", { class: "spacer" }), button("Cancel", () => dialog.close()), save));
  form.onsubmit = async (event) => {
    event.preventDefault();
    save.disabled = true;
    try {
      await submit(Object.fromEntries(Object.entries(inputs).map(([key, input]) => [key, input.value])));
      dialog.close();
    } catch (error) {
      problem.textContent = error.message;
    }
    save.disabled = false;
  };
  const dialog = openDialog(title, form);
  Object.values(inputs)[0]?.select();
}

function confirmDialog(title, text, action, work) {
  const dialog = openDialog(title,
    el("p", {}, text),
    el("div", { class: "row" }, el("span", { class: "spacer" }),
      button("Cancel", () => dialog.close()),
      button(action, async () => { if (await act(work)) dialog.close(); }, "danger")));
}

// Sign in

function showSignIn(setupNeeded) {
  signedIn = false;
  $("tabs").hidden = $("account").hidden = $("version").hidden = true;
  const problem = el("p", { class: "error", role: "alert" });
  const code = el("input", { autocomplete: "off", placeholder: "ABCD-EFGH", required: true });
  const password = el("input", {
    type: "password", required: true, autocomplete: setupNeeded ? "new-password" : "current-password", minLength: setupNeeded ? 10 : 1,
  });
  const form = el("form", { class: "card stack sign-in" },
    el("h2", {}, setupNeeded ? "Set up NetStick" : "Sign in"),
    setupNeeded && el("p", { class: "muted" },
      "You can find the setup code in the container logs. In Portainer, open the netstick container and click Logs."),
    setupNeeded && el("label", { class: "field" }, "Setup code", code),
    el("label", { class: "field" }, setupNeeded ? "Choose a password (at least 10 characters)" : "Password", password),
    problem,
    el("button", { class: "primary" }, setupNeeded ? "Start" : "Sign in"));
  form.onsubmit = async (event) => {
    event.preventDefault();
    try {
      await api("POST", setupNeeded ? "/api/setup" : "/api/login", { code: code.value, password: password.value });
      await start();
    } catch (error) {
      problem.textContent = error.message;
    }
  };
  $("view").replaceChildren(form);
  (setupNeeded ? code : password).focus();
}

$("account").onclick = () => {
  const dialog = openDialog("Account",
    el("div", { class: "row" },
      button("Change password", () => {
        dialog.close();
        formDialog("Change password", [
          { key: "current", label: "Current password", type: "password", autocomplete: "current-password", required: true },
          { key: "password", label: "New password (at least 10 characters)", type: "password", autocomplete: "new-password", minLength: 10, required: true },
        ], "Change", async (values) => {
          await api("POST", "/api/password", values);
          toast("Password changed. You are signed out on other devices.");
        });
      }),
      button("Sign out", async () => {
        await api("POST", "/api/logout").catch(() => {});
        dialog.close();
        showSignIn(false);
      }),
      el("span", { class: "spacer" }),
      button("Close", () => dialog.close())));
};

// Pages

/** Get the current page from the URL, for example "#library/12" for folder 12 and "#sticks/3" for the files on stick 3. */
function currentPage() {
  const [page, text] = location.hash.slice(1).split("/");
  const id = Number(text);
  if (page === "sticks") return { page, stick: sticks.find((stick) => stick.id === id) };
  return { page: "library", folderId: folderById(id) ? id : null };
}

function render() {
  if (!signedIn) return;
  const { page, folderId, stick } = currentPage();
  for (const link of $("tabs").children) {
    if (link.getAttribute("href") === `#${page}`) link.setAttribute("aria-current", "page");
    else link.removeAttribute("aria-current");
  }
  const focused = document.activeElement?.dataset?.key;
  $("view").replaceChildren(stick ? filesPage(stick) : page === "sticks" ? sticksPage() : libraryPage(folderId));
  if (focused) $("view").querySelector(`[data-key="${focused}"]`)?.focus();
  for (const dialog of document.querySelectorAll("dialog")) dialog.redraw?.();
}
addEventListener("hashchange", render);

// Library

const uploads = el("div", { class: "uploads", "aria-live": "polite" });

/** Get the sticks that contain this item, directly or through a parent folder. */
function sticksWith(kind, item) {
  const parentId = parentOf(kind, item);
  const above = pathTo(parentId).map((folder) => folder.id);
  return sticks.flatMap((stick) => {
    const direct = (kind === "folder" ? stick.folderIds : stick.fileIds).includes(item.id);
    const folder = folderById(above.find((id) => stick.folderIds.includes(id)));
    const via = stick.mirror ? "the mirror" : folder?.name ?? (kind === "file" && parentId === null && stick.root ? "Root" : null);
    return direct || via ? [{ stick, direct, via }] : [];
  });
}

const parentOf = (kind, item) => (kind === "folder" ? item.parentId : item.folderId);
const pageOf = (folderId) => (folderId === null ? "#library" : `#library/${folderId}`);

/** Put an item on a stick or take it off. For the kind "root" there is no item. */
function assign(stick, kind, item, on) {
  const path = kind === "root" ? "root" : `${kind}s/${item.id}`;
  return api(on ? "PUT" : "DELETE", `/api/sticks/${stick.id}/${path}`);
}

/** Create a button for each stick that puts a folder or the root on that stick. */
function stickToggles(kind, folder) {
  const on = new Map(kind === "root" ? [] : sticksWith("folder", folder).map((entry) => [entry.stick.id, entry]));
  return el("div", { class: "toggles", role: "group", "aria-label": `Sticks for ${folder?.name ?? "Root"}` }, sticks.map((stick) => {
    const via = on.get(stick.id)?.via;
    const pressed = stick.mirror || (kind === "root" ? stick.root : on.has(stick.id));
    return el("button", {
      type: "button", class: "toggle", "aria-pressed": String(pressed), disabled: stick.mirror || Boolean(via),
      title: stick.mirror ? `${stick.name} mirrors the whole server` : via ? `On ${stick.name} through folder ${via}` : pressed ? `Take off ${stick.name}` : `Put on ${stick.name}`,
      data: { key: `${kind}-${folder?.id ?? 0}-${stick.id}` },
      onclick: () => act(() => assign(stick, kind, folder, !pressed)),
    }, stick.name);
  }));
}

// Rename, move and delete

async function rename(kind, item, name) {
  const patch = (value) => api("PATCH", `/api/${kind}s/${item.id}`, { name: value });
  return act(() => patch(name), `Renamed to ${name}`, () => patch(item.name));
}

async function move(kind, item, parentId) {
  const key = kind === "folder" ? "parentId" : "folderId";
  const patch = (id) => api("PATCH", `/api/${kind}s/${item.id}`, { [key]: id });
  const old = parentOf(kind, item);
  return act(() => patch(parentId), `${item.name} moved to ${folderById(parentId)?.name ?? "Root"}`, () => patch(old));
}

async function remove(kind, item) {
  const wasOpen = kind === "folder" && currentPage().folderId === item.id;
  let trashId;
  await act(async () => {
    ({ trashId } = await api("DELETE", `/api/${kind}s/${item.id}`));
    if (wasOpen) location.hash = pageOf(item.parentId);
  }, `${item.name} deleted`, async () => {
    await api("POST", `/api/trash/${trashId}/restore`);
    if (wasOpen) location.hash = pageOf(item.id);
  });
}

/** Check if an item can be moved to this folder. */
function canMoveTo(kind, item, folderId) {
  if (parentOf(kind, item) === folderId) return false;
  return kind === "file" || !pathTo(folderId).some((folder) => folder.id === item.id);
}

// The item that is being dragged.
let dragged = null;

function makeDraggable(node, kind, item) {
  node.draggable = true;
  node.addEventListener("dragstart", (event) => {
    dragged = { kind, item };
    event.dataTransfer.effectAllowed = "move";
    event.dataTransfer.setData("text/plain", item.name);
    // Wait, so the picture under the mouse is not faded too.
    setTimeout(() => node.classList.add("dragging"));
  });
  node.addEventListener("dragend", () => {
    dragged = null;
    node.classList.remove("dragging");
  });
  return node;
}

function makeDropTarget(node, folderId) {
  const fits = () => dragged && canMoveTo(dragged.kind, dragged.item, folderId);
  node.addEventListener("dragover", (event) => {
    if (!fits()) return;
    event.preventDefault();
    node.classList.add("target");
  });
  node.addEventListener("dragleave", (event) => {
    if (!node.contains(event.relatedTarget)) node.classList.remove("target");
  });
  node.addEventListener("drop", (event) => {
    if (!fits()) return;
    event.preventDefault();
    node.classList.remove("target");
    move(dragged.kind, dragged.item, folderId);
  });
  return node;
}

/**
 * Create a text box that is shown in place of a text. Enter saves and Escape cancels.
 * `selected` is the number of characters to select, the default is all.
 */
function editBox({ label, value, save, cancel, selected = value.length, ...props }) {
  const input = el("input", { value, "aria-label": label, autocomplete: "off", ...props });
  const form = el("form", { class: "edit" }, input,
    iconButton("save", "Save", null, { type: "submit" }), iconButton("cancel", "Cancel", cancel));
  form.onsubmit = (event) => {
    event.preventDefault();
    const text = input.value.trim();
    if (text === value) cancel();
    else save(text);
  };
  form.onkeydown = (event) => {
    if (event.key !== "Escape") return;
    event.preventDefault(); // or the dialog closes too
    cancel();
  };
  // The box is not on the page yet.
  queueMicrotask(() => {
    input.focus();
    input.setSelectionRange(0, selected);
  });
  return form;
}

/** Create the name of an item with buttons to rename, move and delete it. */
function itemTitle(kind, item, tag) {
  const box = el("div", { class: "item-title" });
  const show = () => {
    const tools = el("span", { class: "tools" },
      iconButton("rename", `Rename ${item.name}`, edit, { data: { key: "rename" } }),
      iconButton("move", `Move ${item.name}`, () => moveMenu(tools, kind, item), { data: { key: "move" }, "aria-haspopup": "true" }),
      iconButton("delete", `Delete ${item.name}`, () => remove(kind, item)));
    box.replaceChildren(el(tag, {}, item.name), tools);
  };
  const edit = () => {
    // Leave the file extension out of the selection.
    const dot = kind === "file" ? item.name.lastIndexOf(".") : -1;
    box.replaceChildren(editBox({
      label: "New name", value: item.name, maxLength: 95, required: true, selected: dot > 0 ? dot : undefined,
      save: (name) => rename(kind, item, name),
      cancel: () => {
        show();
        box.querySelector(".rename").focus();
      },
    }));
  };
  show();
  return box;
}

/** Open a list of folders under the buttons, one click moves the item. */
function moveMenu(tools, kind, item) {
  const opener = tools.querySelector(".move");
  if (tools.querySelector(".menu")) return tools.closeMenu();
  const places = el("div", { class: "places" });
  const add = (id, name, depth) => {
    const here = parentOf(kind, item) === id;
    const place = el("button", { type: "button", disabled: here, onclick: () => { tools.closeMenu(); move(kind, item, id); } },
      folderIcon(), el("span", {}, name, here && el("span", { class: "small" }, " (it is here now)")));
    place.style.paddingLeft = `${12 + depth * 20}px`;
    places.append(place);
  };
  add(null, "Root", 0);
  (function walk(id, depth) {
    for (const folder of foldersIn(id)) {
      if (kind === "folder" && folder.id === item.id) continue;
      add(folder.id, folder.name, depth);
      walk(folder.id, depth + 1);
    }
  })(null, 0);
  const menu = el("div", { class: "menu", role: "group", "aria-label": `Move ${item.name} to` }, el("p", { class: "small muted" }, "Move to"), places);

  const outside = (event) => { if (!tools.contains(event.target)) tools.closeMenu(); };
  tools.closeMenu = () => {
    document.removeEventListener("mousedown", outside);
    menu.remove();
  };
  menu.onkeydown = (event) => {
    if (event.key !== "Escape") return;
    event.preventDefault();
    tools.closeMenu();
    opener.focus();
  };
  document.addEventListener("mousedown", outside);
  tools.append(menu);
  // Keep the menu inside the page or dialog.
  const area = (tools.closest("dialog") ?? document.body).getBoundingClientRect();
  const { left } = menu.getBoundingClientRect();
  if (left < area.left + 12) menu.style.right = `${left - area.left - 12}px`;
  places.querySelector("button:enabled")?.focus();
}

async function trashDialog() {
  const list = el("ul", { class: "items" });
  const empty = button("Delete all for good", () => {
    dialog.close();
    confirmDialog("Delete these for good?", "You can't undo this.", "Delete", () => api("DELETE", "/api/trash"));
  }, "danger");
  const draw = async () => {
    const items = await api("GET", "/api/trash");
    empty.hidden = items.length === 0;
    list.replaceChildren(...(items.length ? items.map((item) =>
      el("li", {},
        el("span", {}, item.name, el("span", { class: "small muted" },
          ` ${item.kind === "folder" ? `${count(item.fileCount, "file")}, ` : ""}${formatBytes(item.bytes)}, deleted ${ago(item.deletedAt)}`)),
        el("button", {
          type: "button", "aria-label": `Restore ${item.name}`,
          onclick: () => act(() => api("POST", `/api/trash/${item.id}/restore`), `${item.name} restored`).then(draw),
        }, "Restore"))) : [el("li", { class: "muted" }, "Nothing here.")]));
  };
  const dialog = openDialog("Recently deleted",
    el("p", { class: "small muted" }, "Deleted files are kept for 30 days."),
    list,
    el("div", { class: "row" }, empty, el("span", { class: "spacer" }), button("Close", () => dialog.close())));
  await draw().catch((error) => toast(error.message));
}

function libraryPage(folderId) {
  const path = pathTo(folderId);
  const folder = folderById(folderId);
  const crumbs = el("div", { class: "crumbs" });
  for (const above of [{ id: null, name: "Library" }, ...path].slice(0, -1)) {
    crumbs.append(makeDropTarget(el("a", { href: pageOf(above.id) }, above.name), above.id), el("span", { "aria-hidden": "true" }, "/"));
  }
  crumbs.append(folder ? itemTitle("folder", folder, "strong") : el("strong", {}, "Library"));

  const picker = el("input", { type: "file", multiple: true, hidden: true });
  picker.onchange = () => uploadAll([...picker.files], folderId);

  const folders = foldersIn(folderId);
  const files = filesIn(folderId);

  const page = el("div", { class: "stack" },
    el("div", { class: "row" },
      crumbs,
      el("span", { class: "spacer" }),
      button("New folder", () =>
        formDialog("New folder", [{ key: "name", label: "Name", required: true, maxLength: 95 }], "Create", async ({ name }) => {
          await api("POST", "/api/folders", { parentId: folderId, name });
          await refresh();
        })),
      button("Upload files", () => picker.click(), "primary"),
      picker),
    folder && sticks.length > 0 && el("div", { class: "row on-sticks" }, el("span", { class: "muted" }, "Sticks:"), stickToggles("folder", folder)),
    uploads,
    folders.length > 0 && el("div", { class: "folders" }, folders.map(folderRow)),
    !folder && (files.length > 0 || sticks.some((stick) => stick.root || stick.mirror)) &&
      el("div", { class: "row root" }, el("h2", {}, "Root"), stickToggles("root")),
    files.length > 0 && el("div", { class: "grid" }, files.map(fileTile)),
    folders.length + files.length === 0 && el("div", { class: "empty muted" },
      folder ? "This folder is empty. Drop files here or click Upload files." : "Your library is empty. Drop files here or click Upload files."),
    !folder && el("div", {}, button("Recently deleted", trashDialog, "quiet muted small")));

  page.ondragover = (event) => {
    if (dragged || !event.dataTransfer.types.includes("Files")) return;
    event.preventDefault();
    page.classList.add("drop");
  };
  page.ondragleave = (event) => { if (!page.contains(event.relatedTarget)) page.classList.remove("drop"); };
  page.ondrop = (event) => {
    if (dragged || !event.dataTransfer.types.includes("Files")) return;
    event.preventDefault();
    page.classList.remove("drop");
    // Skip folders, the browser gives them to us as empty files.
    const entries = [...event.dataTransfer.items].filter((item) => item.kind === "file")
      .map((item) => ({ file: item.getAsFile(), isFolder: item.webkitGetAsEntry?.()?.isDirectory }));
    if (entries.some((entry) => entry.isFolder)) toast("You can't upload folders yet. Drop the files instead.");
    uploadAll(entries.filter((entry) => !entry.isFolder && entry.file).map((entry) => entry.file), folderId);
  };
  return page;
}

function folderRow(folder) {
  const inside = foldersIn(folder.id).length + filesIn(folder.id).length;
  const row = el("div", { class: "folder" },
    el("a", { href: pageOf(folder.id), draggable: false },
      folderIcon(),
      el("span", { class: "label" },
        el("span", { class: "name", title: folder.name }, folder.name),
        el("span", { class: "small muted" }, count(inside, "item")))),
    stickToggles("folder", folder));
  return makeDropTarget(makeDraggable(row, "folder", folder), folder.id);
}

// Draw previews when they scroll into view, drawing them all at once is slow.
const lazyArt = new IntersectionObserver((entries) => {
  for (const { isIntersecting, target } of entries) {
    if (!isIntersecting) continue;
    lazyArt.unobserve(target);
    target.drawArt();
  }
}, { rootMargin: "200px" });

// Keep the drawn previews, so they don't flicker when the page is rendered again.
const drawnArt = new Map();

function fileArt(file) {
  const key = `${file.id} ${file.sha256} ${file.name}`;
  if (drawnArt.has(key)) return drawnArt.get(key);
  const extension = file.name.includes(".") ? file.name.split(".").pop().toUpperCase().slice(0, 8) : "FILE";
  const art = el("span", { class: "art" }, extension);
  if (canPreview(file)) {
    art.drawArt = async () => {
      const preview = await openPreview(file);
      if (!preview?.draw) return;
      const canvas = el("canvas", { width: 400, height: 300 });
      preview.draw(canvas);
      art.replaceChildren(canvas);
      art.classList.add("drawn");
      drawnArt.set(key, art);
      if (drawnArt.size > 200) drawnArt.delete(drawnArt.keys().next().value);
    };
    lazyArt.observe(art);
  }
  return art;
}

function fileTile(file) {
  const on = sticksWith("file", file);
  const tile = el("a", {
    class: "tile", href: `/api/files/${file.id}/content`,
    onclick: (event) => {
      event.preventDefault();
      fileDialog(file.id);
    },
  },
    fileArt(file),
    el("span", { class: "label" },
      el("span", { class: "name", title: file.name }, file.name),
      el("span", { class: "small muted" }, formatBytes(file.size) + (on.length ? ` · ${count(on.length, "stick")}` : ""))));
  return makeDraggable(tile, "file", file);
}

/** Create checkboxes to choose the sticks for a file. */
function stickChecks(file) {
  const section = el("section", { class: "part" }, el("h3", {}, "Sticks"));
  if (!sticks.length) {
    section.append(el("p", { class: "muted" }, "You have no sticks yet. Add one on the Sticks page."));
    return section;
  }
  const on = new Map(sticksWith("file", file).map((entry) => [entry.stick.id, entry]));
  section.append(el("div", { class: "checks" }, sticks.map((stick) => {
    const entry = on.get(stick.id);
    const box = el("input", { type: "checkbox", checked: Boolean(entry), disabled: Boolean(entry?.via), data: { key: `check-${stick.id}` } });
    box.onchange = async () => {
      box.disabled = true;
      const wanted = box.checked;
      const ok = await act(() => assign(stick, "file", file, wanted));
      if (!ok) box.checked = !wanted;
      box.disabled = false;
    };
    return el("label", {}, box, el("span", {}, stick.name,
      entry?.via && el("span", { class: "small muted" }, entry.stick.mirror ? " (mirrors the whole server)" : ` (in ${entry.via})`)));
  })));
  return section;
}

function fileDialog(id) {
  const file = library.files.find((other) => other.id === id);
  const preview = el("div", { class: "preview", hidden: true });
  const facts = el("dl", {});
  const addFact = (label, value) => facts.append(el("div", {}, el("dt", {}, label), el("dd", {}, value)));
  addFact("File size", formatBytes(file.size));
  addFact("Added", new Date(file.updatedAt).toLocaleDateString());

  const title = el("div");
  const checks = el("div");
  const dialog = openDialog("", title, preview, facts, checks,
    el("section", { class: "part" }, el("div", { class: "row" },
      el("a", { class: "button", href: `/api/files/${file.id}/content` }, "Download"),
      el("span", { class: "spacer" }),
      button("Close", () => dialog.close()))));

  let shown = "";
  /** Show the name and sticks again after a change. */
  dialog.redraw = () => {
    const latest = library.files.find((other) => other.id === id);
    if (!latest) return dialog.close();
    dialog.setAttribute("aria-label", latest.name);
    const state = JSON.stringify([latest, sticks.map((stick) => stick.name), sticksWith("file", latest)
      .map(({ stick, direct, via }) => [stick.id, direct, via])]);
    if (state === shown) return;
    shown = state;
    const focused = document.activeElement?.dataset?.key;
    title.replaceChildren(itemTitle("file", latest, "h2"));
    checks.replaceChildren(stickChecks(latest));
    if (focused) dialog.querySelector(`[data-key="${focused}"]`)?.focus();
  };
  dialog.redraw();

  if (!canPreview(file)) return;
  openPreview(file).then((result) => {
    if (!result) return;
    if (result.draw) {
      const canvas = el("canvas", { width: 1000, height: 750, role: "img", "aria-label": `Preview of ${file.name}` });
      result.draw(canvas);
      preview.append(canvas);
      preview.classList.add("drawn");
      preview.hidden = false;
    } else if (result.text) {
      preview.append(el("pre", { tabIndex: 0 }, result.text));
      preview.hidden = false;
    }
    for (const [label, value] of result.facts ?? []) addFact(label, value);
    if (result.colors) {
      facts.after(el("div", { class: "threads", role: "img", "aria-label": "Thread colours in sewing order" },
        result.colors.map((color) => {
          const dot = el("i");
          dot.style.background = color;
          return dot;
        })));
    }
  });
}

/** Upload files one by one. */
async function uploadAll(files, folderId) {
  let sent = 0;
  for (const file of files) if (await uploadOne(file, folderId, false)) sent++;
  if (sent) await refresh().catch(() => {});
}

function uploadOne(file, folderId, replace) {
  const state = el("span", { class: "muted" }, "Waiting");
  const bar = el("progress", { max: 1, value: 0 });
  const row = el("div", { class: "upload" }, el("span", { class: "name" }, file.name), state, bar);
  uploads.append(row);
  const finish = (problem, ...actions) => {
    bar.remove();
    state.className = "row error";
    state.replaceChildren(problem, ...actions, button("Dismiss", () => row.remove(), "quiet"));
  };
  if (file.size > library.maxUploadBytes) {
    finish(`Too large, the maximum is ${formatBytes(library.maxUploadBytes)}`);
    return Promise.resolve(false);
  }
  return new Promise((resolve) => {
    // Use XMLHttpRequest, because fetch() has no upload progress.
    const request = new XMLHttpRequest();
    const query = new URLSearchParams({ folder: folderId ?? "", name: file.name, ...(replace ? { replace: "1" } : {}) });
    request.open("POST", `/api/files?${query}`);
    request.setRequestHeader("X-NetStick", "1");
    request.setRequestHeader("Content-Type", "application/octet-stream");
    request.upload.onprogress = (event) => {
      bar.value = event.loaded / event.total;
      state.textContent = `${Math.round(bar.value * 100)}%`;
    };
    request.onerror = () => { finish("The connection was lost."); resolve(false); };
    request.onload = () => {
      if (request.status === 201) {
        row.remove();
        resolve(true);
        return;
      }
      let problem = `The server answered ${request.status}.`;
      try { problem = JSON.parse(request.responseText).error; } catch { /* keep the status */ }
      const isFile = filesIn(folderId).some((other) => other.name.toLowerCase() === file.name.toLowerCase());
      finish(problem, request.status === 409 && !replace && isFile
        ? button("Replace it", async () => {
            row.remove();
            if (await uploadOne(file, folderId, true)) await refresh().catch(() => {});
          })
        : null);
      if (request.status === 401) showSignIn(false);
      resolve(false);
    };
    request.send(file);
  });
}

// Sticks

// Pairing codes to show, by stick id.
const pairCodes = new Map();
let addingStick = false;

function sticksPage() {
  const page = el("div", { class: "stack" },
    el("div", { class: "row" },
      el("h2", {}, "Sticks"),
      el("span", { class: "spacer" }),
      button("Add stick", () => {
        addingStick = true;
        render();
      }, "primary")),
    sticks.length || addingStick
      ? el("div", { class: "sticks" }, sticks.map(stickCard), addingStick && newStickCard())
      : el("div", { class: "empty muted" }, "You have no sticks yet. Click Add stick to add one."));
  return page;
}

function newStickCard() {
  return el("article", { class: "card" }, el("div", { class: "stick-title" }, el("span", { class: "dot" }), editBox({
    label: "Name of the new stick", value: "", placeholder: "Name of the stick", required: true, maxLength: 60,
    save: (name) => act(async () => {
      const { stick, pairCode } = await api("POST", "/api/sticks", { name });
      pairCodes.set(stick.id, pairCode);
      addingStick = false;
    }),
    cancel: () => {
      addingStick = false;
      render();
    },
  })));
}

function stickState(stick) {
  if (!stick.paired) return { text: "Not paired yet", cls: "muted" };
  if (stick.error) return { text: stick.error, cls: "error" };
  if (stick.upToDate) return { text: stick.online ? "Up to date" : `Up to date, last seen ${ago(stick.lastSeenAt)}`, cls: "muted" };
  return { text: stick.online ? "Syncing" : `Not synced, last seen ${ago(stick.lastSeenAt)}`, cls: "warn" };
}

function updateStick(stick, change, done) {
  const patch = (values) => api("PATCH", `/api/sticks/${stick.id}`, values);
  const old = Object.fromEntries(Object.keys(change).map((key) => [key, stick[key]]));
  return act(() => patch(change), done, done && (() => patch(old)));
}

/** Create a line with a text that can be edited in place. */
function editable(content, label, box, ...tools) {
  const line = el("div", { class: "editable" });
  const show = () => line.replaceChildren(content, iconButton("rename", label, edit), ...tools);
  const edit = () => line.replaceChildren(editBox({
    ...box,
    cancel: () => {
      show();
      line.querySelector(".rename").focus();
    },
  }));
  show();
  return line;
}

/** Describe what is on a stick, for example "Christmas, Flowers and 3 more". */
function contentsText(stick) {
  if (stick.mirror) return "Everything on the server";
  const names = [
    ...(stick.root ? ["Root"] : []),
    ...stick.folderIds.map(folderById).filter(Boolean).sort(byName).map((folder) => folder.name),
    ...library.files.filter((file) => stick.fileIds.includes(file.id)).sort(byName).map((file) => file.name),
  ];
  if (names.length === 0) return "Nothing chosen yet";
  return names.length > 3 ? `${names.slice(0, 2).join(", ")} and ${names.length - 2} more` : names.join(", ");
}

function mirrorSwitch(stick) {
  return el("button", {
    type: "button", class: "switch", role: "switch", "aria-checked": String(stick.mirror), "aria-label": `Mirror the whole server to ${stick.name}`,
    data: { key: `mirror-${stick.id}` },
    onclick: () => updateStick(stick, { mirror: !stick.mirror }),
  });
}

/** Create the warnings about files that can't be on this stick. */
function stickWarnings(stick) {
  const tooBig = stick.totalBytes !== null && stick.fileBytes > stick.totalBytes;
  return [
    tooBig && el("p", { class: "warn small" },
      `This doesn't fit. You chose ${formatBytes(stick.fileBytes)}, but the stick holds ${formatBytes(stick.totalBytes)}.`),
    stick.skipped.length > 0 && el("details", { class: "warn small" },
      el("summary", {}, `${count(stick.skipped.length, "file")} can't be synced`),
      el("ul", {}, stick.skipped.slice(0, 100).map(({ path, reason }) => el("li", {}, `${path}: ${reason}`)))),
  ];
}

/** Create the box with the pairing code, or a button to get one. */
function pairing(stick) {
  const code = stick.pairing && pairCodes.get(stick.id);
  if (!code) {
    return el("div", {}, button(stick.paired ? "Pair again" : "Get pairing code", () => act(async () => {
      const { pairCode } = await api("POST", `/api/sticks/${stick.id}/pair-code`);
      pairCodes.set(stick.id, pairCode);
    })));
  }
  return el("div", { class: "pairing small" },
    el("p", {}, "Enter this address and code on the stick:"),
    el("p", { class: "address" }, location.origin),
    /^(localhost|127\.|\[::1\])/.test(location.hostname) && el("p", { class: "warn" },
      "This address only works on this computer. Use the IP address of your server on the stick."),
    el("strong", { class: "code" }, code),
    el("div", { class: "row" }, el("span", { class: "muted" }, "Valid for 15 minutes"), el("span", { class: "spacer" }),
      button("Hide", () => {
        pairCodes.delete(stick.id);
        render();
      }, "quiet")));
}

function stickCard(stick) {
  const state = stickState(stick);
  const used = stick.totalBytes === null ? null : stick.totalBytes - stick.freeBytes;
  const facts = [
    ["Board", stick.board], ["Firmware", stick.firmware],
    ["Last seen", stick.lastSeenAt && ago(stick.lastSeenAt)], ["Last synced", stick.syncedAt && ago(stick.syncedAt)],
  ].filter(([, value]) => value);

  return el("article", { class: "card stack" },
    el("div", { class: "stick-title" },
      el("span", { class: `dot ${stick.online ? "on" : ""}`, role: "img", "aria-label": stick.online ? "Online" : "Offline" }),
      editable(el("h3", {}, stick.name), `Rename ${stick.name}`, {
        label: "New name", value: stick.name, required: true, maxLength: 60,
        save: (name) => updateStick(stick, { name }, `Renamed to ${name}`),
      }, iconButton("delete", `Remove ${stick.name}`, () => act(
        () => api("DELETE", `/api/sticks/${stick.id}`), `${stick.name} removed`, () => api("POST", `/api/sticks/${stick.id}/restore`))))),
    el("p", { class: state.cls }, state.text),
    !stick.paired && pairing(stick),
    used !== null && el("div", {},
      el("meter", { min: 0, max: stick.totalBytes, value: used, "aria-label": "Space used" }),
      el("p", { class: "small muted" }, `${formatBytes(stick.freeBytes)} free of ${formatBytes(stick.totalBytes)}`)),
    el("section", { class: "part" },
      el("div", { class: "contents" },
        el("div", {},
          el("div", {}, `${count(stick.fileCount, "file")}, ${formatBytes(stick.fileBytes)}`),
          el("div", { class: "small muted name", title: contentsText(stick) }, contentsText(stick))),
        !stick.mirror && el("a", { class: "button", href: `#sticks/${stick.id}`, "aria-label": `Choose files for ${stick.name}` }, "Choose files")),
      el("div", { class: "contents" }, el("span", {}, "Mirror the whole server"), mirrorSwitch(stick)),
      stick.ownFiles?.count > 0 && el("p", { class: "small muted" }, `${count(stick.ownFiles.count, "other file")} on the stick`),
      stickWarnings(stick)),
    facts.length > 0 && el("section", { class: "part" },
      el("dl", { class: "facts" }, facts.map(([label, value]) => el("div", {}, el("dt", {}, label), el("dd", {}, value))))),
    el("section", { class: "part" },
      el("div", { class: "base" },
        el("div", { class: "small muted" }, "Folder on the stick"),
        editable(el("span", {}, stick.basePath || "Top of the drive"), `Change the folder on ${stick.name}`, {
          label: "Folder on the stick", value: stick.basePath, placeholder: "Top of the drive",
          save: (basePath) => updateStick(stick, { basePath }, "Folder on the stick changed"),
        }),
        el("p", { class: "small muted hint" },
          "Only needed if your machine reads files from a fixed folder, like EMB/Embf on some Janome machines.")),
      stick.paired && pairing(stick)));
}

// Files on a stick

// What the files page shows. It is kept when the page is rendered again.
const view = { stickId: null, open: new Set(), find: "", onlyChosen: false };
const MAX_FOUND = 200;

/** Wait for the last change before starting a new one, so quick clicks don't undo each other. */
let lastChange = Promise.resolve();
function choose(stickId, change) {
  lastChange = lastChange.then(async () => {
    const stick = sticks.find((other) => other.id === stickId);
    if (!stick) return;
    const old = { root: stick.root, folderIds: stick.folderIds, fileIds: stick.fileIds };
    const next = { root: stick.root, folders: new Set(stick.folderIds), files: new Set(stick.fileIds) };
    const message = change(next);
    const put = (contents) => api("PUT", `/api/sticks/${stickId}/contents`, contents);
    await act(() => put({ root: next.root, folderIds: [...next.folders], fileIds: [...next.files] }), message, message && (() => put(old)));
  });
}

/**
 * Change the choice for one file or folder.
 * @returns A message if a folder is not chosen as a whole anymore
 */
function toggleItem(next, kind, item) {
  const chosen = kind === "folder" ? next.folders : next.files;
  const parentId = parentOf(kind, item);
  const path = pathTo(parentId);
  const top = path.findIndex((folder) => next.folders.has(folder.id));
  if (top >= 0) {
    // Take one item out of a chosen folder. Choose the rest of that folder one by one.
    const keep = new Set([...path.map((folder) => folder.id), kind === "folder" ? item.id : null]);
    for (const folder of path.slice(top)) {
      next.folders.delete(folder.id);
      for (const child of foldersIn(folder.id)) if (!keep.has(child.id)) next.folders.add(child.id);
      for (const file of filesIn(folder.id)) next.files.add(file.id);
    }
    chosen.delete(item.id);
    return `New files in ${path[top].name} are not added automatically anymore`;
  }
  if (kind === "file" && parentId === null && next.root) {
    next.root = false;
    for (const file of filesIn(null)) next.files.add(file.id);
    next.files.delete(item.id);
    return "New files in Root are not added automatically anymore";
  }
  if (chosen.has(item.id)) {
    chosen.delete(item.id);
    return;
  }
  chosen.add(item.id);
  if (kind === "folder") {
    const inside = (id) => pathTo(id).some((folder) => folder.id === item.id);
    for (const id of next.folders) if (id !== item.id && inside(id)) next.folders.delete(id);
    for (const file of library.files) if (inside(file.folderId)) next.files.delete(file.id);
  }
}

function toggleRoot(next) {
  next.root = !next.root;
  if (next.root) for (const file of filesIn(null)) next.files.delete(file.id);
}

/** Show the files on a stick that NetStick didn't put there. */
function ownFilesList(stick) {
  const list = el("div", { class: "stack" });
  let own = null;
  const draw = () => {
    if (!own) return;
    const find = view.find.trim().toLowerCase();
    const found = own.files.filter((file) => file.path.toLowerCase().includes(find)).sort((a, b) => b.blocks - a.blocks);
    const rows = found.slice(0, MAX_FOUND).map((file) => {
      const slash = file.path.lastIndexOf("/");
      const name = file.path.slice(slash + 1);
      return el("div", { class: "line own" }, fileIcon(),
        el("div", { class: "label" },
          el("span", { class: "name", title: file.path }, name),
          slash > 0 && el("span", { class: "name small muted" }, file.path.slice(0, slash).replaceAll("/", " / ")),
          file.blocks && el("div", { class: "small error" }, "The library has a different file with this name. Delete or rename one of them.")),
        el("span", { class: "small muted info" }, formatBytes(file.size)));
    });
    const hidden = found.length - rows.length + (find ? 0 : own.count - own.files.length);
    list.replaceChildren(
      el("div", { class: "tree" }, rows.length ? rows : el("p", { class: "nothing muted" }, own.count === 0 ? "There are no other files on this stick." : "Nothing found.")),
      ...(hidden > 0 ? [el("p", { class: "small muted" }, `And ${count(hidden, "more file")}.`)] : []));
  };

  if (!stick.ownFiles) {
    list.append(el("p", { class: "small muted" }, "This stick hasn't sent a list of its files yet. It may need newer firmware."));
  } else {
    api("GET", `/api/sticks/${stick.id}/own-files`).then((answer) => {
      own = answer;
      draw();
    }, (error) => list.replaceChildren(el("p", { class: "error" }, error.message)));
  }
  const section = el("section", { class: "stack", id: "own-files" },
    el("div", {},
      el("h2", {}, "Other files on the stick"),
      el("p", { class: "small muted" }, "NetStick didn't put these here. It won't change or delete them.")),
    list);
  return { section, draw };
}

function filesPage(stick) {
  if (view.stickId !== stick.id) Object.assign(view, { stickId: stick.id, open: new Set(), find: "", onlyChosen: false });
  const list = el("div", { class: "tree" });
  const own = ownFilesList(stick);

  const draw = () => {
    const chosenFolders = new Set(stick.folderIds);
    const chosenFiles = new Set(stick.fileIds);
    const childFolders = Map.groupBy([...library.folders].sort(byName), (folder) => folder.parentId);
    const childFiles = Map.groupBy([...library.files].sort(byName), (file) => file.folderId);
    // Count the files in each folder, and how many of them are on this stick.
    const totals = new Map();
    const fileOn = new Set();
    (function add(id, covered) {
      const total = { all: 0, on: 0, covered };
      for (const file of childFiles.get(id) ?? []) {
        total.all++;
        if (!covered && !chosenFiles.has(file.id) && !(id === null && stick.root)) continue;
        total.on++;
        fileOn.add(file.id);
      }
      if (id === null) totals.set("root", { ...total, covered: stick.root });
      for (const folder of childFolders.get(id) ?? []) {
        const inside = add(folder.id, covered || chosenFolders.has(folder.id));
        total.all += inside.all;
        total.on += inside.on;
      }
      totals.set(id, total);
      return total;
    })(null, false);

    const rows = [];
    const row = (kind, item, depth, checked, info) => {
      const key = `${kind}-${item.id}`;
      const isFile = kind === "file";
      const toggle = () => choose(stick.id, (next) => (kind === "root" ? toggleRoot(next) : toggleItem(next, kind, item)));
      const expand = () => {
        if (!view.open.delete(item.id)) view.open.add(item.id);
        draw();
        list.querySelector(`[data-key="open-${key}"]`)?.focus();
      };
      const open = view.open.has(item.id);
      const line = el("div", { class: "line" },
        el("button", {
          type: "button", class: "check", role: "checkbox", "aria-checked": checked, "aria-label": `${isFile ? "File" : "Folder"} ${item.name}`,
          data: { key }, onclick: toggle,
        }),
        el("button", {
          type: "button", class: `open ${open ? "is-open" : ""}`, onclick: isFile ? toggle : expand, data: { key: `open-${key}` },
          ...(isFile ? { tabIndex: -1 } : { "aria-expanded": String(open) }),
        }, isFile ? fileIcon() : folderIcon(), el("span", { class: isFile ? "name" : "name strong", title: item.name }, item.name), el("span", { class: "small muted info" }, info)));
      line.style.paddingLeft = `${depth * 26 + 4}px`;
      rows.push(line);
    };
    const fileRow = (file, depth, info = formatBytes(file.size)) => row("file", file, depth, String(fileOn.has(file.id)), info);
    const folderRow = (kind, folder, depth) => {
      const { all, on, covered } = totals.get(folder.id);
      const some = !covered && on > 0;
      row(kind, folder, depth, covered ? "true" : some ? "mixed" : "false", some ? `${on} of ${count(all, "file")}` : count(all, "file"));
    };
    const wanted = (folder) => !view.onlyChosen || totals.get(folder.id).on > 0 || totals.get(folder.id).covered;
    const filesOf = (id) => (childFiles.get(id) ?? []).filter((file) => !view.onlyChosen || fileOn.has(file.id));
    const walk = (id, depth) => {
      for (const folder of (childFolders.get(id) ?? []).filter(wanted)) {
        folderRow("folder", folder, depth);
        if (!view.open.has(folder.id)) continue;
        walk(folder.id, depth + 1);
        for (const file of filesOf(folder.id)) fileRow(file, depth + 1);
      }
    };
    const root = { id: "root", name: "Root" };
    const find = view.find.trim().toLowerCase();
    if (find) {
      const matches = (item) => item.name.toLowerCase().includes(find);
      const folders = [...childFolders.values()].flat().filter((folder) => matches(folder) && wanted(folder));
      const files = [...childFiles.values()].flat().filter((file) => matches(file) && (!view.onlyChosen || fileOn.has(file.id)));
      for (const folder of folders.slice(0, MAX_FOUND)) {
        folderRow("folder", folder, 0);
        if (view.open.has(folder.id)) {
          walk(folder.id, 1);
          for (const file of filesOf(folder.id)) fileRow(file, 1);
        }
      }
      for (const file of files.slice(0, MAX_FOUND)) fileRow(file, 0, pathText(file.folderId) || "Root");
      if (files.length > MAX_FOUND || folders.length > MAX_FOUND) rows.push(el("p", { class: "nothing muted" }, `Only the first ${MAX_FOUND} are shown. Type more to find the rest.`));
    } else {
      walk(null, 0);
      if ((childFiles.has(null) || stick.root) && wanted(root)) {
        folderRow("root", root, 0);
        if (view.open.has("root")) for (const file of filesOf(null)) fileRow(file, 1);
      }
    }
    const empty = library.folders.length + library.files.length === 0 ? "Your library is empty. Upload some files first."
      : find ? "Nothing found." : "Nothing chosen yet.";
    list.replaceChildren(...(rows.length ? rows : [el("p", { class: "nothing muted" }, empty)]));
  };

  const search = el("input", {
    type: "search", value: view.find, placeholder: "Search files and folders", "aria-label": "Search files and folders", data: { key: "find" },
    oninput: () => {
      view.find = search.value;
      draw();
      own.draw();
    },
  });
  const tab = (text, onlyChosen) => el("button", {
    type: "button", "aria-pressed": String(view.onlyChosen === onlyChosen), data: { key: `only-${onlyChosen}` },
    onclick: () => {
      view.onlyChosen = onlyChosen;
      render();
    },
  }, text);
  if (!stick.mirror) draw();

  return el("div", { class: "stack" },
    el("div", { class: "row" },
      el("div", { class: "crumbs" }, el("a", { href: "#sticks" }, "Sticks"), el("span", { "aria-hidden": "true" }, "/"), el("strong", {}, stick.name)),
      el("span", { class: "spacer" }),
      el("div", { class: "total" },
        el("strong", {}, `${count(stick.fileCount, "file")}, ${formatBytes(stick.fileBytes)}`),
        stick.totalBytes !== null && el("div", { class: "small muted" }, `The stick holds ${formatBytes(stick.totalBytes)}`))),
    stickWarnings(stick),
    el("div", { class: "card contents" },
      el("div", {}, el("strong", {}, "Mirror the whole server"),
        el("p", { class: "small muted" }, "Put all files and folders on this stick, and everything you add later.")),
      mirrorSwitch(stick)),
    ...(stick.mirror ? [el("p", { class: "empty muted" },
      "Everything on the server goes on this stick. Turn off the mirror to choose files again. Your old choice is kept.")] : [
      el("div", { class: "finder" }, search, el("div", { class: "tabs", role: "group", "aria-label": "Show" }, tab("All", false), tab("On this stick", true))),
      list,
      el("p", { class: "small muted" }, "If you choose a folder, new files in it are added too. Root is for files that are not in a folder."),
    ]),
    own.section);
}

// Start

async function start() {
  const session = await api("GET", "/api/session");
  if (!session.signedIn) return showSignIn(session.setupNeeded);
  signedIn = true;
  $("version").textContent = `NetStick ${session.version}`;
  $("tabs").hidden = $("account").hidden = $("version").hidden = false;
  await refresh();
}

/** Check if the sticks page can be refreshed without disturbing the user. */
function canRefresh() {
  const { page, stick } = currentPage();
  return signedIn && !document.hidden && page === "sticks" && !stick && !document.querySelector("dialog, #view form");
}

// Refresh the sticks page every 5 seconds.
setInterval(async () => {
  if (!canRefresh()) return;
  try {
    const before = sticks;
    const latest = await api("GET", "/api/sticks");
    // Skip this one if something else changed in the meantime.
    if (!canRefresh() || sticks !== before) return;
    sticks = latest;
    // Only render if the text changed, because rendering loses the focus.
    const shown = latest.map((stick) => JSON.stringify([stick, stickState(stick).text, stick.syncedAt && ago(stick.syncedAt), stick.lastSeenAt && ago(stick.lastSeenAt)],
      (key, value) => (key === "lastSeenAt" || key === "syncedAt" ? undefined : value))).join();
    if (shown !== lastShown) render();
    lastShown = shown;
  } catch { /* try again next time */ }
}, 5000);
let lastShown = "";

start().catch((error) => $("view").replaceChildren(el("p", { class: "error" }, error.message)));
