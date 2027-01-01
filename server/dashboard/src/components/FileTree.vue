<script setup lang="ts">
// The files and folders of the library, with a checkbox for each to put it on the stick.
import { computed, reactive } from "vue";
import type { Folder, LibraryFile, Stick } from "../../../src/types.ts";
import { count, formatBytes } from "../lib/format.ts";
import { type Check, type FolderState, overview } from "../../../src/selection.ts";
import { sorted, sortText } from "../lib/sort.ts";
import type { Place } from "../../../src/tree.ts";
import { toggleOnStick, tree } from "../store.ts";
import ItemIcon from "./ItemIcon.vue";

const props = defineProps<{ stick: Stick; find: string; onlyOnStick: boolean }>();
const MAX_FOUND = 200;

interface Row {
  key: string;
  place: Place;
  name: string;
  depth: number;
  check: Check;
  info: string;
  /** Null for files, they can't be opened. */
  open: boolean | null;
}

/** The keys of the open folders. */
const opened = reactive(new Set<string>());
const now = computed(() => overview(tree.value, props.stick));
const find = computed(() => props.find.trim().toLowerCase());

const isShown = (state: FolderState) => !props.onlyOnStick || state.filesOn > 0 || state.check === "true";
const foldersIn = (id: number | null) => sorted(tree.value.foldersIn(id)).filter((folder) => isShown(now.value.folders.get(folder.id)!));
const isFileShown = (file: LibraryFile) => !props.onlyOnStick || now.value.files.has(file.id);

function fileRow(file: LibraryFile, depth: number, info = sortText(file) || formatBytes(file.size)): Row {
  const check = now.value.files.has(file.id) ? "true" : "false";
  return { key: `file-${file.id}`, place: { kind: "file", id: file.id }, name: file.name, depth, check, info, open: null };
}

/** Make the row of a folder, and the rows inside it if it is open. */
function folderRows(folder: Folder, depth: number): Row[] {
  const key = `folder-${folder.id}`;
  const row = stateRow(key, { kind: "folder", id: folder.id }, folder.name, depth, now.value.folders.get(folder.id)!);
  if (!row.open) return [row];
  return [
    row,
    ...foldersIn(folder.id).flatMap((child) => folderRows(child, depth + 1)),
    ...sorted(tree.value.filesIn(folder.id)).filter(isFileShown).map((file) => fileRow(file, depth + 1)),
  ];
}

function rootRows(): Row[] {
  const row = stateRow("root", { kind: "root" }, "Root", 0, now.value.root);
  return row.open ? [row, ...sorted(tree.value.filesIn(null)).filter(isFileShown).map((file) => fileRow(file, 1))] : [row];
}

function stateRow(key: string, place: Place, name: string, depth: number, { files, filesOn, check }: FolderState): Row {
  const info = check === "mixed" ? `${filesOn} of ${count(files, "file")}` : count(files, "file");
  return { key, place, name, depth, check, info, open: opened.has(key) };
}

const found = computed(() => {
  const matches = (item: Folder | LibraryFile) => item.name.toLowerCase().includes(find.value);
  const folders = sorted(tree.value.folders).filter((folder) => matches(folder) && isShown(now.value.folders.get(folder.id)!));
  const files = sorted(tree.value.files).filter((file) => matches(file) && isFileShown(file));
  return {
    rows: [
      ...folders.slice(0, MAX_FOUND).flatMap((folder) => folderRows(folder, 0).map((row) => ({ ...row, key: `${folder.id} ${row.key}`, openKey: row.key }))),
      ...files.slice(0, MAX_FOUND).map((file) => fileRow(file, 0, tree.value.pathText(file.folderId) || "Root")),
    ],
    more: folders.length > MAX_FOUND || files.length > MAX_FOUND,
  };
});

const rows = computed<(Row & { openKey?: string })[]>(() => {
  if (find.value) return found.value.rows;
  const { root } = now.value;
  const hasRoot = tree.value.filesIn(null).length > 0 || root.check === "true";
  return [...foldersIn(null).flatMap((folder) => folderRows(folder, 0)), ...(hasRoot && isShown(root) ? rootRows() : [])];
});

const empty = computed(() => {
  if (!tree.value.folders.length && !tree.value.files.length) return "Your library is empty. Upload some files first.";
  return find.value ? "Nothing found." : "Nothing chosen yet.";
});

const toggle = (row: Row) => toggleOnStick(props.stick.id, row.place);

function openOrClose(row: Row & { openKey?: string }) {
  const key = row.openKey ?? row.key;
  if (!opened.delete(key)) opened.add(key);
}
</script>

<template>
  <div class="tree">
    <div v-for="row in rows" :key="row.key" class="line" :style="{ paddingLeft: `${row.depth * 26 + 4}px` }">
      <button
        type="button" class="check-area" role="checkbox" :aria-checked="row.check"
        :aria-label="`${row.open === null ? 'File' : 'Folder'} ${row.name}`"
        :title="row.check === 'true' ? `Take ${row.name} off the stick` : `Put ${row.name} on the stick`" @click="toggle(row)"
      ></button>
      <button
        type="button" class="open" :class="{ 'is-open': row.open }" :aria-expanded="row.open ?? undefined"
        :tabindex="row.open === null ? -1 : undefined" @click="row.open === null ? toggle(row) : openOrClose(row)"
      >
        <ItemIcon :file="row.open === null ? row.name : undefined" />
        <span class="name" :class="{ strong: row.open !== null }" :title="row.name">{{ row.name }}</span>
        <span class="small muted info">{{ row.info }}</span>
      </button>
    </div>
    <p v-if="!rows.length" class="nothing muted">{{ empty }}</p>
    <p v-else-if="find && found.more" class="nothing muted">Only the first {{ MAX_FOUND }} are shown. Type more to find the rest.</p>
  </div>
</template>

<style>
.tree { overflow: hidden; border: 1px solid var(--border); background: var(--surface); }
.line { display: flex; align-items: center; min-height: 48px; padding-right: 14px; border-top: 1px solid var(--border); }
.line:first-child { border-top: 0; }
.line:hover { background: var(--soft); }
.line button { border: 0; background: none; }
.line .check-area { flex: none; width: 44px; height: 48px; padding: 0; }
.line .check-area::before { content: ""; display: grid; place-items: center; width: 22px; height: 22px; border: 2px solid var(--control); background: var(--surface); color: var(--on-accent); font: 600 15px/1 var(--font-text); }
.line .check-area:not([aria-checked=false])::before { border-color: var(--accent); background: var(--accent); }
.line .check-area[aria-checked=true]::before { content: "✓"; }
.line .check-area[aria-checked=mixed]::before { content: "–"; }
.line .open { justify-content: flex-start; gap: 10px; flex: 1; min-width: 0; min-height: 48px; padding: 0 4px; font-weight: 400; text-align: left; }
.line .open[aria-expanded]::before { content: ""; flex: none; width: 8px; height: 8px; margin: 0 4px 0 2px; border: solid var(--muted); border-width: 2px 2px 0 0; transform: rotate(45deg); }
.line .open.is-open::before { transform: rotate(135deg); }
.line .name { flex: 1; min-width: 0; }
.line .strong { font-weight: 600; }
.line .info { flex: none; max-width: 45%; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.nothing { padding: 40px 18px; text-align: center; }
</style>
