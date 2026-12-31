<script setup lang="ts">
import { computed } from "vue";
import type { LibraryFile } from "../../../src/types.ts";
import { useDraggable } from "../lib/dragging.ts";
import { count, formatBytes } from "../lib/format.ts";
import { placeOnStick } from "../../../src/selection.ts";
import { sticks, tree } from "../store.ts";
import FileArt from "./FileArt.vue";

const props = defineProps<{ file: LibraryFile }>();
const emit = defineEmits<{ open: [] }>();
const { isDragged, events } = useDraggable(() => ({ kind: "file", item: props.file }));
const onSticks = computed(() => sticks.value.filter((stick) => placeOnStick(tree.value, stick, { kind: "file", id: props.file.id }).on).length);
</script>

<template>
  <a class="tile" :class="{ dragging: isDragged }" :href="`/api/files/${file.id}/content`" draggable="true" v-on="events" @click.prevent="emit('open')">
    <FileArt :file="file" />
    <span class="label">
      <span class="name strong" :title="file.name">{{ file.name }}</span>
      <span class="small muted">{{ formatBytes(file.size) }}{{ onSticks ? ` · ${count(onSticks, "stick")}` : "" }}</span>
    </span>
  </a>
</template>

<style>
.tile { display: flex; flex-direction: column; min-width: 0; overflow: hidden; border: 1px solid var(--border); background: var(--surface); color: inherit; text-decoration: none; }
.tile:hover { border-color: var(--control); }
.tile .label { width: 100%; min-width: 0; padding: var(--space-2) var(--space-3); border-top: 1px solid var(--border); }
.tile .strong { font-weight: 600; }
</style>
