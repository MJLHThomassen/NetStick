<script setup lang="ts">
import { onMounted, shallowRef } from "vue";
import type { TrashItem } from "../../../src/types.ts";
import BaseDialog from "../components/BaseDialog.vue";
import EmptyBox from "../components/EmptyBox.vue";
import ItemIcon from "../components/ItemIcon.vue";
import { ago, count, formatBytes, messageOf } from "../lib/format.ts";
import { act, api, showToast } from "../store.ts";

const items = shallowRef<TrashItem[]>([]);
const loaded = shallowRef(false);
const confirming = shallowRef(false);

async function load() {
  try {
    items.value = await api<TrashItem[]>("GET", "/api/trash");
    loaded.value = true;
  } catch (error) {
    showToast(messageOf(error));
  }
}
onMounted(load);

async function restore(item: TrashItem) {
  await act(() => api("POST", `/api/trash/${item.id}/restore`), `${item.name} restored`);
  await load();
}

async function emptyTrash() {
  confirming.value = false;
  await act(() => api("DELETE", "/api/trash"), "Trash emptied");
  await load();
}
</script>

<template>
  <div class="stack page">
    <div class="row">
      <div class="crumbs"><a href="#library">Library</a><span aria-hidden="true">/</span><strong>Trash</strong></div>
      <span class="spacer"></span>
      <button v-if="items.length" type="button" class="danger" @click="confirming = true">Empty Trash</button>
    </div>
    <p class="muted">Files and folders stay here for 30 days. Restore them to put them back in the library.</p>
    <div v-if="items.length" class="folders">
      <div v-for="item in items" :key="item.id" class="folder in-trash">
        <ItemIcon :file="item.kind === 'file' ? item.name : undefined" />
        <span class="label">
          <span class="name strong" :title="item.name">{{ item.name }}</span>
          <span class="small muted">{{ item.kind === "folder" ? `${count(item.fileCount, "file")}, ` : "" }}{{ formatBytes(item.bytes) }}, deleted {{ ago(item.deletedAt) }}</span>
        </span>
        <button type="button" :aria-label="`Restore ${item.name}`" @click="restore(item)">Restore</button>
      </div>
    </div>
    <EmptyBox v-else-if="loaded" icon="check">The trash is empty.</EmptyBox>

    <BaseDialog v-if="confirming" label="Are you sure?" @close="confirming = false">
      <h2>Are you sure?</h2>
      <p>This deletes {{ count(items.length, "item") }} for good. You can't undo this.</p>
      <div class="row">
        <span class="spacer"></span>
        <button type="button" @click="confirming = false">Cancel</button>
        <button type="button" class="danger" @click="emptyTrash">Empty Trash</button>
      </div>
    </BaseDialog>
  </div>
</template>

<style>
.folder.in-trash { flex-direction: row; align-items: center; }
.folder.in-trash .label { flex: 1; }
</style>
