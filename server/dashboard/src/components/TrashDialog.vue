<script setup lang="ts">
import { onMounted, shallowRef } from "vue";
import type { TrashItem } from "../../../src/types.ts";
import { ago, count, formatBytes, messageOf } from "../lib/format.ts";
import { act, api, showToast } from "../store.ts";
import BaseDialog from "./BaseDialog.vue";

const emit = defineEmits<{ close: [] }>();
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

async function deleteAll() {
  if (await act(() => api("DELETE", "/api/trash"))) emit("close");
}
</script>

<template>
  <BaseDialog v-if="confirming" key="confirm" label="Delete these for good?" @close="emit('close')">
    <h2>Delete these for good?</h2>
    <p>You can't undo this.</p>
    <div class="row">
      <span class="spacer"></span>
      <button type="button" @click="emit('close')">Cancel</button>
      <button type="button" class="danger" @click="deleteAll">Delete</button>
    </div>
  </BaseDialog>
  <BaseDialog v-else key="list" label="Recently deleted" @close="emit('close')">
    <h2>Recently deleted</h2>
    <p class="small muted">Deleted files are kept for 30 days.</p>
    <ul class="items">
      <li v-for="item in items" :key="item.id">
        <span>
          {{ item.name }}
          <span class="small muted">{{ item.kind === "folder" ? `${count(item.fileCount, "file")}, ` : "" }}{{ formatBytes(item.bytes) }}, deleted {{ ago(item.deletedAt) }}</span>
        </span>
        <button type="button" :aria-label="`Restore ${item.name}`" @click="restore(item)">Restore</button>
      </li>
      <li v-if="loaded && !items.length" class="muted">Nothing here.</li>
    </ul>
    <div class="row">
      <button v-if="items.length" type="button" class="danger" @click="confirming = true">Delete all for good</button>
      <span class="spacer"></span>
      <button type="button" @click="emit('close')">Close</button>
    </div>
  </BaseDialog>
</template>

<style>
ul.items { list-style: none; margin: 0; padding: 0; }
ul.items li { display: flex; align-items: center; gap: var(--space-2); min-width: 0; min-height: 48px; }
ul.items li + li { border-top: 1px solid var(--border); }
ul.items li > span:first-child { flex: 1; min-width: 0; overflow-wrap: anywhere; }
ul.items button { flex: none; min-height: 36px; padding: 2px 12px; font-size: 14px; }
</style>
