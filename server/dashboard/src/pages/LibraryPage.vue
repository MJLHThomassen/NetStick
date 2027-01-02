<script setup lang="ts">
import { computed, shallowRef, useTemplateRef, watch } from "vue";
import type { Folder } from "../../../src/types.ts";
import CrumbLink from "../components/CrumbLink.vue";
import EmptyBox from "../components/EmptyBox.vue";
import FileDialog from "../components/FileDialog.vue";
import FileRow from "../components/FileRow.vue";
import FileTile from "../components/FileTile.vue";
import FirmwareNews from "../components/FirmwareNews.vue";
import FolderTile from "../components/FolderTile.vue";
import FolderRow from "../components/FolderRow.vue";
import FormDialog from "../components/FormDialog.vue";
import ItemTitle from "../components/ItemTitle.vue";
import IconButton from "../components/IconButton.vue";
import LayoutButtons from "../components/LayoutButtons.vue";
import LibraryMenu from "../components/LibraryMenu.vue";
import LineIcon from "../components/LineIcon.vue";
import ServerSpace from "../components/ServerSpace.vue";
import SortButton from "../components/SortButton.vue";
import StickNames from "../components/StickNames.vue";
import StickToggles from "../components/StickToggles.vue";
import WhatsNew from "../components/WhatsNew.vue";
import UploadList from "../components/UploadList.vue";
import { isNarrow } from "../lib/narrow.ts";
import { sorted } from "../lib/sort.ts";
import { usesStickMenu } from "../lib/stick-menu.ts";
import { uploadAll } from "../lib/uploads.ts";
import { api, dragged, layout, library, openFileId, refresh, showToast, sticks, tree } from "../store.ts";

/** Without a folder, this is the top of the library. */
const props = defineProps<{ folder?: Folder }>();
const folderId = computed(() => props.folder?.id ?? null);
const folders = computed(() => sorted(tree.value.foldersIn(folderId.value)));
const files = computed(() => sorted(tree.value.filesIn(folderId.value)));
const above = computed(() => (props.folder ? tree.value.pathTo(props.folder.parentId) : []));

const picker = useTemplateRef("picker");
const newFolder = shallowRef<string | null>(null);
const openFile = computed(() => (openFileId.value === null ? undefined : tree.value.file(openFileId.value)));
watch(folderId, () => (openFileId.value = null));
// Forget a deleted file, or its dialog opens again after Undo.
watch(openFile, (file) => {
  if (!file) openFileId.value = null;
});

async function createFolder() {
  await api("POST", "/api/folders", { parentId: folderId.value, name: newFolder.value });
  await refresh();
}

function uploadPicked() {
  void uploadAll([...picker.value!.files!], folderId.value);
  picker.value!.value = "";
}

// Drop files from the computer to upload them.
const isDropTarget = shallowRef(false);
const hasFiles = (event: DragEvent) => !dragged.value && event.dataTransfer!.types.includes("Files");

function dragOver(event: DragEvent) {
  if (!hasFiles(event)) return;
  event.preventDefault();
  isDropTarget.value = true;
}

function dragLeave(event: DragEvent) {
  if (!(event.currentTarget as Node).contains(event.relatedTarget as Node | null)) isDropTarget.value = false;
}

function drop(event: DragEvent) {
  if (!hasFiles(event)) return;
  event.preventDefault();
  isDropTarget.value = false;
  // Skip folders, the browser gives them to us as empty files.
  const entries = [...event.dataTransfer!.items].filter((item) => item.kind === "file")
    .map((item) => ({ file: item.getAsFile(), isFolder: item.webkitGetAsEntry?.()?.isDirectory }));
  if (entries.some((entry) => entry.isFolder)) showToast("You can't upload folders yet. Drop the files instead.");
  void uploadAll(entries.flatMap((entry) => (entry.file && !entry.isFolder ? [entry.file] : [])), folderId.value);
}
</script>

<template>
  <div class="stack page" :class="{ drop: isDropTarget }" @dragover="dragOver" @dragleave="dragLeave" @drop="drop">
    <div class="row library-title">
      <div class="crumbs">
        <a v-if="folder && isNarrow" class="up" :href="folder.parentId === null ? '#library' : `#library/${folder.parentId}`"><LineIcon name="back" />{{ above.at(-1)?.name ?? "Library" }}</a>
        <template v-else-if="folder">
          <CrumbLink :folder-id="null" name="Library" /><span aria-hidden="true">/</span>
          <template v-for="parent in above" :key="parent.id">
            <CrumbLink :folder-id="parent.id" :name="parent.name" /><span aria-hidden="true">/</span>
          </template>
          <ItemTitle :key="folder.id" kind="folder" :item="folder" />
        </template>
        <strong v-else>Library</strong>
      </div>
      <span class="spacer"></span>
      <template v-if="folder && !sticks.length && !isNarrow">
        <SortButton />
        <LayoutButtons />
      </template>
      <template v-if="isNarrow">
        <IconButton icon="new-folder" label="New folder" @click="newFolder = ''" />
        <LibraryMenu />
      </template>
      <button v-else type="button" @click="newFolder = ''">New folder</button>
      <button type="button" class="primary" @click="picker!.click()">Upload{{ isNarrow ? "" : " files" }}</button>
      <input ref="picker" type="file" multiple hidden @change="uploadPicked">
    </div>
    <div v-if="folder && isNarrow" class="crumbs folder-title"><ItemTitle :key="folder.id" kind="folder" :item="folder" /></div>
    <ServerSpace v-if="isNarrow && !folder && library.storage" :storage="library.storage" />
    <div v-if="!isNarrow && !folder" class="row">
      <ServerSpace v-if="library.storage" :storage="library.storage" />
      <span class="spacer"></span>
      <a class="button" href="#trash"><LineIcon name="delete" />Trash<span v-if="library.trashCount" class="muted">{{ library.trashCount }}</span></a>
      <SortButton />
      <LayoutButtons />
    </div>
    <div v-if="folder && sticks.length" class="row on-sticks">
      <span class="muted">{{ usesStickMenu ? "On" : "Sticks:" }}<template v-if="usesStickMenu">: <StickNames :place="{ kind: 'folder', id: folder.id }" /></template></span>
      <StickToggles :place="{ kind: 'folder', id: folder.id }" :name="folder.name" />
      <template v-if="!isNarrow">
        <span class="spacer"></span>
        <SortButton />
        <LayoutButtons />
      </template>
    </div>
    <WhatsNew v-if="!folder && (tree.files.length || sticks.length)" />
    <FirmwareNews v-if="!folder && (tree.files.length || sticks.length)" />
    <UploadList />
    <div v-if="folders.length && layout !== 'list'" class="grid" :class="{ large: layout === 'large' }">
      <FolderTile v-for="child in folders" :key="child.id" :folder="child" />
    </div>
    <div v-else-if="folders.length" class="folders">
      <FolderRow v-for="child in folders" :key="child.id" :folder="child" />
    </div>
    <div v-if="!folder && (files.length || sticks.some((stick) => stick.root || stick.mirror))" class="row root">
      <h2>Root</h2>
      <span v-if="usesStickMenu" class="name small muted"><StickNames :place="{ kind: 'root' }" /></span>
      <StickToggles :place="{ kind: 'root' }" name="Root" />
    </div>
    <div v-if="files.length && layout === 'list'" class="folders">
      <FileRow v-for="file in files" :key="file.id" :file="file" @open="openFileId = file.id" />
    </div>
    <div v-else-if="files.length" class="grid" :class="{ large: layout === 'large' }">
      <FileTile v-for="file in files" :key="file.id" :file="file" @open="openFileId = file.id" />
    </div>
    <EmptyBox v-if="!folders.length && !files.length" icon="folder">
      {{ folder ? "This folder is empty." : "Your library is empty." }} Drop files here or click Upload files.
    </EmptyBox>

    <FormDialog v-if="newFolder !== null" title="New folder" action="Create" :save="createFolder" @close="newFolder = null">
      <label class="field">Name <input v-model="newFolder" required maxlength="95"></label>
    </FormDialog>
    <FileDialog v-if="openFile" :key="openFile.id" :file="openFile" @close="openFileId = null" />
  </div>
</template>

<style>
.crumbs .editable form { margin-left: 6px; }
.crumbs .editable form input { width: 260px; font: 700 24px/28px var(--font-title); }
.root .name { flex: 1; min-width: 0; }
.root { justify-content: space-between; padding-right: 15px; }
.grid { display: grid; gap: var(--space-3); grid-template-columns: repeat(auto-fill, minmax(170px, 1fr)); }
.grid.large { grid-template-columns: repeat(auto-fill, minmax(min(100%, 320px), 1fr)); }
.root + .grid, .root + .folders { margin-top: calc(-1 * var(--space-2)); }
.dragging { opacity: .4; }
.folder.target, .crumbs > a.target { position: relative; background: var(--accent-tint); outline: 2px solid var(--accent); }
.drop { outline: 3px dashed var(--accent); outline-offset: 8px; }

@media (max-width: 560px) {
  .grid:not(.large) { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .crumbs .editable form input { width: 100%; }
  .library-title { gap: 0; flex-wrap: nowrap; }
  .library-title .crumbs { flex: 1; flex-wrap: nowrap; }
  .library-title .spacer { display: none; }
  .library-title .primary { flex: none; }
  .crumbs .up { display: flex; align-items: center; min-height: 44px; font: 600 16px/1.3 var(--font-text); }
  .folder-title { margin-top: calc(-1 * var(--space-4)); }
  .folder-title strong { padding-left: 0; }
  .library-title .primary { margin-left: var(--space-2); }
  .on-sticks, .root { flex-wrap: nowrap; justify-content: space-between; padding-right: 5px; }
}
</style>
