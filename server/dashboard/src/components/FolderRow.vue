<script setup lang="ts">
import { computed } from "vue";
import type { Folder } from "../../../src/types.ts";
import { useDraggable, useDropTarget } from "../lib/dragging.ts";
import { count } from "../lib/format.ts";
import { sortText } from "../lib/sort.ts";
import { pageOf, tree } from "../store.ts";
import { usesStickMenu } from "../lib/stick-menu.ts";
import ItemIcon from "./ItemIcon.vue";
import StickNames from "./StickNames.vue";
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
      <ItemIcon />
      <span class="label">
        <span class="name strong" :title="folder.name">{{ folder.name }}</span>
        <span class="name small muted">{{ count(inside, "item") }}{{ sortText(folder) && ` · ${sortText(folder)}` }}<template v-if="usesStickMenu"> · <StickNames :place="{ kind: 'folder', id: folder.id }" /></template></span>
      </span>
    </a>
    <StickToggles :place="{ kind: 'folder', id: folder.id }" :name="folder.name" />
  </div>
</template>

<style>
.folder { display: flex; align-items: center; gap: 10px 16px; padding: 10px 14px; background: var(--surface); }
.folder > a { display: flex; align-items: center; gap: var(--space-3); flex: 1; min-width: 0; color: inherit; text-decoration: none; }
.folder:hover { background: var(--soft); }
.folder .label { min-width: 0; }
.folder .strong { font-weight: 600; }
.folder .toggles { justify-content: flex-end; max-width: 65%; }

@media (max-width: 560px) {
  .folder { padding-right: 4px; }
}
</style>
