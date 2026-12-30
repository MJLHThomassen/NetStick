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
  if (seconds < 5400) return `${Math.round(seconds / 60)} minutes ago`;
  if (seconds < 129600) return `${Math.round(seconds / 3600)} hours ago`;
  return `${Math.round(seconds / 86400)} days ago`;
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
  $("tabs").hidden = $("account").hidden = true;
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

/** Get the current page from the URL, for example "#library/12" for folder 12. */
function currentPage() {
  const [page, id] = location.hash.slice(1).split("/");
  const folderId = folderById(Number(id)) ? Number(id) : null;
  return page === "sticks" ? { page } : { page: "library", folderId };
}

function render() {
  if (!signedIn) return;
  const { page, folderId } = currentPage();
  for (const link of $("tabs").children) {
    if (link.getAttribute("href") === `#${page}`) link.setAttribute("aria-current", "page");
    else link.removeAttribute("aria-current");
  }
  const focused = document.activeElement?.dataset?.key;
  $("view").replaceChildren(page === "sticks" ? sticksPage() : libraryPage(folderId));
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
    const via = folder?.name ?? (kind === "file" && parentId === null && stick.root ? "Root" : null);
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
    const pressed = kind === "root" ? stick.root : on.has(stick.id);
    return el("button", {
      type: "button", class: "toggle", "aria-pressed": String(pressed), disabled: Boolean(via),
      title: via ? `On ${stick.name} through folder ${via}` : pressed ? `Take off ${stick.name}` : `Put on ${stick.name}`,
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
    const input = el("input", { value: item.name, maxLength: 95, required: true, "aria-label": "New name", autocomplete: "off" });
    const cancel = () => {
      show();
      box.querySelector(".rename").focus();
    };
    const form = el("form", {}, input,
      iconButton("save", "Save", null, { type: "submit" }), iconButton("cancel", "Cancel", cancel));
    form.onsubmit = (event) => {
      event.preventDefault();
      const name = input.value.trim();
      if (name === item.name) cancel();
      else rename(kind, item, name);
    };
    form.onkeydown = (event) => {
      if (event.key !== "Escape") return;
      event.preventDefault(); // or the dialog closes too
      cancel();
    };
    box.replaceChildren(form);
    input.focus();
    // Leave the file extension out of the selection.
    const dot = kind === "file" ? item.name.lastIndexOf(".") : -1;
    input.setSelectionRange(0, dot > 0 ? dot : item.name.length);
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
    !folder && (files.length > 0 || sticks.some((stick) => stick.root)) &&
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
      entry?.via && el("span", { class: "small muted" }, ` (in ${entry.via})`)));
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

function sticksPage() {
  return el("div", { class: "stack" },
    el("div", { class: "row" },
      el("h2", {}, "Sticks"),
      el("span", { class: "spacer" }),
      button("Add stick", () =>
        formDialog("Add a stick", [{ key: "name", label: "Name", placeholder: "Sewing room", required: true, maxLength: 60 }], "Add", async ({ name }) => {
          const { stick, pairCode } = await api("POST", "/api/sticks", { name });
          await refresh();
          pairDialog(stick, pairCode);
        }), "primary")),
    sticks.length
      ? el("div", { class: "sticks" }, sticks.map(stickCard))
      : el("div", { class: "empty muted" }, "You have no sticks yet. Click Add stick to add one."));
}

function pairDialog(stick, pairCode) {
  const dialog = openDialog(`Pair ${stick.name}`,
    el("p", {}, "Enter this address and code on the stick:"),
    el("p", {}, el("span", { class: "chip" }, location.origin)),
    /^(localhost|127\.|\[::1\])/.test(location.hostname) && el("p", { class: "small warn" },
      "This address only works on this computer. Use the IP address of your server on the stick."),
    el("div", { class: "code" }, pairCode),
    el("p", { class: "small muted" }, "The code is valid for 15 minutes. You can get a new one under Options."),
    el("div", { class: "row" }, el("span", { class: "spacer" }), button("Done", () => dialog.close(), "primary")));
}

function stickState(stick) {
  if (!stick.paired) return { text: "Not paired yet", cls: "muted" };
  if (stick.error) return { text: stick.error, cls: "error" };
  if (stick.upToDate) return { text: stick.online ? "Up to date" : `Up to date, last seen ${ago(stick.lastSeenAt)}`, cls: "muted" };
  return { text: stick.online ? "Syncing" : `Not synced, last seen ${ago(stick.lastSeenAt)}`, cls: "warn" };
}

function stickCard(stick) {
  const state = stickState(stick);
  const items = [
    ...(stick.root ? [{ kind: "root", item: { name: "Root" }, text: "Root" }] : []),
    ...stick.folderIds.map((id) => ({ kind: "folder", item: folderById(id), text: `${pathText(id)} (folder)` })),
    ...stick.fileIds.map((id) => ({ kind: "file", item: library.files.find((file) => file.id === id) }))
      .map((entry) => ({ ...entry, text: entry.item && [pathText(entry.item.folderId), entry.item.name].filter(Boolean).join(" / ") })),
  ].filter((entry) => entry.item);
  const used = stick.totalBytes === null ? null : stick.totalBytes - stick.freeBytes;

  return el("article", { class: "card stack" },
    el("div", { class: "row" },
      el("span", { class: `dot ${stick.online ? "on" : ""}`, role: "img", "aria-label": stick.online ? "Online" : "Offline" }),
      el("h3", {}, stick.name),
      el("span", { class: "spacer" }),
      button("Options", () => stickDialog(stick))),
    el("p", { class: state.cls }, state.text),
    used !== null && el("div", {},
      el("meter", { min: 0, max: stick.totalBytes, value: used, "aria-label": "Space used" }),
      el("p", { class: "small muted" }, `${formatBytes(stick.freeBytes)} free of ${formatBytes(stick.totalBytes)}`)),
    el("section", { class: "part" },
      el("div", { class: "row" },
        el("span", {}, `${count(stick.fileCount, "file")}, ${formatBytes(stick.fileBytes)}`),
        el("span", { class: "spacer" }),
        button("Choose files", () => contentsDialog(stick))),
      items.length > 0 && el("ul", { class: "items" }, items.map(({ kind, item, text }) =>
        el("li", {}, el("span", {}, text),
          el("button", {
            type: "button", class: "quiet", "aria-label": `Remove ${item.name} from ${stick.name}`,
            onclick: () => act(() => assign(stick, kind, item, false)),
          }, "Remove")))),
      stick.skipped.length > 0 && el("details", { class: "warn small" },
        el("summary", {}, `${count(stick.skipped.length, "file")} can't be synced`),
        el("ul", {}, stick.skipped.map(({ path, reason }) => el("li", {}, `${path}: ${reason}`))))));
}

/** Open a dialog to choose the files for a stick. */
function contentsDialog(stick) {
  const chosen = { folder: new Set(stick.folderIds), file: new Set(stick.fileIds), root: new Set(stick.root ? [0] : []) };
  const list = el("div", { class: "checks" });
  const draw = () => {
    const rows = [];
    const add = (kind, item, depth, covered) => {
      const box = el("input", { type: "checkbox", checked: covered || chosen[kind].has(item.id), disabled: covered });
      box.onchange = async () => {
        const on = box.checked;
        box.disabled = true;
        if (await act(() => assign(stick, kind, item, on))) {
          if (on) chosen[kind].add(item.id);
          else chosen[kind].delete(item.id);
        }
        const top = list.scrollTop;
        draw();
        list.scrollTop = top;
        list.querySelector(`[data-item="${kind}${item.id}"]`)?.focus();
      };
      box.dataset.item = `${kind}${item.id}`;
      const label = el("label", {}, box, el("span", {}, kind === "file" ? item.name : el("strong", {}, item.name)));
      label.style.paddingLeft = `${4 + depth * 24}px`;
      rows.push(label);
    };
    (function walk(id, depth, covered) {
      for (const folder of foldersIn(id)) {
        add("folder", folder, depth, covered);
        walk(folder.id, depth + 1, covered || chosen.folder.has(folder.id));
      }
      if (id !== null) for (const file of filesIn(id)) add("file", file, depth, covered);
    })(null, 0, false);
    add("root", { id: 0, name: "Root" }, 0, false);
    for (const file of filesIn(null)) add("file", file, 1, chosen.root.has(0));
    list.replaceChildren(...rows);
  };
  draw();
  const empty = library.folders.length + library.files.length === 0;
  const dialog = openDialog(`Files on ${stick.name}`,
    el("p", { class: "muted small" }, empty ? "Your library is empty. Upload some files first." : "If you select a folder, new files in it are synced too. Root is for files that are not in a folder."),
    list,
    el("div", { class: "row" }, el("span", { class: "spacer" }), button("Done", () => dialog.close(), "primary")));
}

function stickDialog(stick) {
  const facts = el("dl", {}, [
    ["Board", stick.board], ["Firmware", stick.firmware],
    ["Last seen", stick.lastSeenAt && ago(stick.lastSeenAt)], ["Last synced", stick.syncedAt && ago(stick.syncedAt)],
  ].filter(([, value]) => value).map(([label, value]) => el("div", {}, el("dt", {}, label), el("dd", {}, value))));
  const dialog = openDialog(stick.name, facts,
    el("div", { class: "row" },
      button("Edit", () => {
        dialog.close();
        formDialog(`Edit ${stick.name}`, [
          { key: "name", label: "Name", value: stick.name, required: true, maxLength: 60 },
          { key: "basePath", label: "Folder on the stick", value: stick.basePath, placeholder: "Top of the drive",
            hint: "Only needed if your machine reads files from a fixed folder, like EMB/Embf on some Janome machines." },
        ], "Save", async (values) => {
          await api("PATCH", `/api/sticks/${stick.id}`, values);
          await refresh();
        });
      }),
      button(stick.paired ? "Pair again" : "Get pairing code", async () => {
        try {
          const { pairCode } = await api("POST", `/api/sticks/${stick.id}/pair-code`);
          dialog.close();
          pairDialog(stick, pairCode);
        } catch (error) {
          toast(error.message);
        }
      }),
      button("Remove", () => {
        dialog.close();
        confirmDialog(`Remove ${stick.name}?`,
          "The stick won't sync anymore. The files on it are not deleted.",
          "Remove", () => api("DELETE", `/api/sticks/${stick.id}`));
      }, "danger"),
      el("span", { class: "spacer" }),
      button("Close", () => dialog.close())));
}

// Start

async function start() {
  const session = await api("GET", "/api/session");
  if (!session.signedIn) return showSignIn(session.setupNeeded);
  signedIn = true;
  $("tabs").hidden = $("account").hidden = false;
  await refresh();
}

// Refresh the sticks page every 5 seconds.
setInterval(async () => {
  if (!signedIn || document.hidden || currentPage().page !== "sticks" || document.querySelector("dialog")) return;
  try {
    const latest = await api("GET", "/api/sticks");
    // Only render if something changed, because rendering loses the focus.
    const shown = (list) => JSON.stringify(list, (key, value) => (key === "lastSeenAt" ? undefined : value));
    const changed = shown(latest) !== shown(sticks);
    sticks = latest;
    if (!changed) return;
    if (currentPage().page === "sticks" && !document.querySelector("dialog")) render();
  } catch { /* try again next time */ }
}, 5000);

start().catch((error) => $("view").replaceChildren(el("p", { class: "error" }, error.message)));
