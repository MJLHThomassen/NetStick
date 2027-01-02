<script setup lang="ts">
import { computed } from "vue";
import type { LibraryFile } from "../../../src/types.ts";
import { useDraggable } from "../lib/dragging.ts";
import { formatBytes } from "../lib/format.ts";
import { isNarrow } from "../lib/narrow.ts";
import { sortText } from "../lib/sort.ts";
import { layout, sticks } from "../store.ts";
import FileArt from "./FileArt.vue";
import StickNames from "./StickNames.vue";
import StickToggles from "./StickToggles.vue";

const props = defineProps<{ file: LibraryFile }>();
const emit = defineEmits<{ open: [] }>();
const { isDragged, events } = useDraggable(() => ({ kind: "file", item: props.file }));
/** Small tiles have no room for this. The color of the stick icon still shows if the file is on a stick. */
const showsSticks = computed(() => sticks.value.length > 0 && (layout.value === "large" || !isNarrow.value));
</script>

<template>
  <div class="tile file-tile" :class="{ dragging: isDragged }" draggable="true" v-on="events">
    <a :href="`/api/files/${file.id}/content`" draggable="false" @click.prevent="emit('open')">
      <FileArt :file="file" />
      <span class="label">
        <span class="name strong" :title="file.name">{{ file.name }}</span>
        <span class="name small muted">{{ sortText(file) || formatBytes(file.size) }}<template v-if="showsSticks"> · <StickNames :place="{ kind: 'file', id: file.id }" short /></template></span>
      </span>
    </a>
    <StickToggles v-if="sticks.length" :place="{ kind: 'file', id: file.id }" :name="file.name" menu />
  </div>
</template>

<style>
/* The menu with sticks is larger than the tile. */
.tile { position: relative; display: flex; flex-direction: column; min-width: 0; border: 1px solid var(--border); background: var(--surface); }
.tile > a { color: inherit; text-decoration: none; }
.tile:hover { border-color: var(--control); }
.tile .label { display: block; min-width: 0; padding: var(--space-2) 48px var(--space-2) var(--space-3); border-top: 1px solid var(--border); }
.tile .strong { font-weight: 600; }
.tile .stick-menu { position: absolute; right: 2px; bottom: 6px; }
</style>
