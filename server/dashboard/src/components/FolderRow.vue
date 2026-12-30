<script setup lang="ts">
import { computed } from "vue";
import type { Folder } from "../../../src/types.ts";
import { useDraggable, useDropTarget } from "../lib/dragging.ts";
import { count } from "../lib/format.ts";
import { pageOf, tree } from "../store.ts";
import FolderIcon from "./FolderIcon.vue";
import StickToggles from "./StickToggles.vue";

const props = defineProps<{ folder: Folder }>();
const inside = computed(() => tree.value.foldersIn(props.folder.id).length + tree.value.filesIn(props.folder.id).length);
const drag = useDraggable(() => ({ kind: "folder", item: props.folder }));
const drop = useDropTarget(() => props.folder.id);
const { isDragged } = drag;
const { isTarget } = drop;
</script>

<template>
  <div class="folder" :class="{ dragging: isDragged, target: isTarget }" draggable="true" v-on="{ ...drag.events, ...drop.events }">
    <a :href="pageOf(folder.id)" draggable="false">
      <FolderIcon />
      <span class="label">
        <span class="name" :title="folder.name">{{ folder.name }}</span>
        <span class="small muted">{{ count(inside, "item") }}</span>
      </span>
    </a>
    <StickToggles :folder="folder" />
  </div>
</template>

<style>
.folder { display: flex; align-items: center; gap: 10px 16px; padding: 12px 14px; background: var(--surface); border: 1px solid var(--border); border-radius: 12px; }
.folder > a { display: flex; align-items: center; gap: 12px; flex: 1; min-width: 0; color: inherit; text-decoration: none; }
.folder:hover { border-color: var(--muted); }
.folder .label { min-width: 0; }
.folder .toggles { justify-content: flex-end; max-width: 65%; }

@media (max-width: 560px) {
  .folder { flex-direction: column; align-items: stretch; }
  .folder .toggles { justify-content: flex-start; max-width: none; }
}
</style>
