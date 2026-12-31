<script setup lang="ts">
import { computed, shallowRef, useTemplateRef, watch } from "vue";
import type { Folder } from "../../../src/types.ts";
import CrumbLink from "../components/CrumbLink.vue";
import EmptyBox from "../components/EmptyBox.vue";
import FileDialog from "../components/FileDialog.vue";
import FileTile from "../components/FileTile.vue";
import FolderRow from "../components/FolderRow.vue";
import FormDialog from "../components/FormDialog.vue";
import ItemTitle from "../components/ItemTitle.vue";
import StickTiles from "../components/StickTiles.vue";
import StickToggles from "../components/StickToggles.vue";
import TrashDialog from "../components/TrashDialog.vue";
import UploadList from "../components/UploadList.vue";
import { uploadAll } from "../lib/uploads.ts";
import { api, dragged, refresh, showToast, sticks, tree } from "../store.ts";

/** Without a folder, this is the top of the library. */
const props = defineProps<{ folder?: Folder }>();
const folderId = computed(() => props.folder?.id ?? null);
const folders = computed(() => tree.value.foldersIn(folderId.value));
const files = computed(() => tree.value.filesIn(folderId.value));
const above = computed(() => (props.folder ? tree.value.pathTo(props.folder.parentId) : []));

const picker = useTemplateRef("picker");
const newFolder = shallowRef<string | null>(null);
const trashOpen = shallowRef(false);
const openFileId = shallowRef<number | null>(null);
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
    <div class="row">
      <div class="crumbs">
        <template v-if="folder">
          <CrumbLink :folder-id="null" name="Library" /><span aria-hidden="true">/</span>
          <template v-for="parent in above" :key="parent.id">
            <CrumbLink :folder-id="parent.id" :name="parent.name" /><span aria-hidden="true">/</span>
          </template>
          <ItemTitle :key="folder.id" kind="folder" :item="folder" />
        </template>
        <strong v-else>Library</strong>
      </div>
      <span class="spacer"></span>
      <button type="button" @click="newFolder = ''">New folder</button>
      <button type="button" class="primary" @click="picker!.click()">Upload files</button>
      <input ref="picker" type="file" multiple hidden @change="uploadPicked">
    </div>
    <StickTiles v-if="!folder && sticks.length" />
    <div v-if="folder && sticks.length" class="row on-sticks">
      <span class="muted">Sticks:</span>
      <StickToggles :folder="folder" />
    </div>
    <UploadList />
    <div v-if="folders.length" class="folders">
      <FolderRow v-for="child in folders" :key="child.id" :folder="child" />
    </div>
    <div v-if="!folder && (files.length || sticks.some((stick) => stick.root || stick.mirror))" class="row root">
      <h2>Root</h2>
      <StickToggles />
    </div>
    <div v-if="files.length" class="grid">
      <FileTile v-for="file in files" :key="file.id" :file="file" @open="openFileId = file.id" />
    </div>
    <EmptyBox v-if="!folders.length && !files.length" icon="folder">
      {{ folder ? "This folder is empty." : "Your library is empty." }} Drop files here or click Upload files.
    </EmptyBox>
    <div v-if="!folder"><button type="button" class="quiet muted small" @click="trashOpen = true">Recently deleted</button></div>

    <FormDialog v-if="newFolder !== null" title="New folder" action="Create" :save="createFolder" @close="newFolder = null">
      <label class="field">Name <input v-model="newFolder" required maxlength="95"></label>
    </FormDialog>
    <TrashDialog v-if="trashOpen" @close="trashOpen = false" />
    <FileDialog v-if="openFile" :key="openFile.id" :file="openFile" @close="openFileId = null" />
  </div>
</template>

<style>
.crumbs .editable form { margin-left: 6px; }
.crumbs .editable form input { width: 260px; font: 700 24px/28px var(--font-title); }
.folders { display: grid; gap: 1px; border: 1px solid var(--border); background: var(--border); }
.root { justify-content: space-between; padding-right: 15px; }
.grid { display: grid; gap: var(--space-3); grid-template-columns: repeat(auto-fill, minmax(170px, 1fr)); }
.root + .grid { margin-top: calc(-1 * var(--space-2)); }
.dragging { opacity: .4; }
.folder.target, .crumbs > a.target { position: relative; background: var(--accent-tint); outline: 2px solid var(--accent); }
.drop { outline: 3px dashed var(--accent); outline-offset: 8px; }

@media (max-width: 560px) {
  .grid { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .crumbs .editable form input { width: 100%; }
}
</style>
