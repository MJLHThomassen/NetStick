<script setup lang="ts">
// A folder in the library, as a tile. In the large view it shows pictures of its files.
import { computed } from "vue";
import type { Folder } from "../../../src/types.ts";
import { useDraggable, useDropTarget } from "../lib/dragging.ts";
import { count } from "../lib/format.ts";
import { isNarrow } from "../lib/narrow.ts";
import { layout, pageOf, sticks, tree } from "../store.ts";
import FileArt from "./FileArt.vue";
import SolidIcon from "./SolidIcon.vue";
import StickNames from "./StickNames.vue";
import StickToggles from "./StickToggles.vue";

const props = defineProps<{ folder: Folder }>();
const MAX_PICTURES = 4;
const files = computed(() => tree.value.filesIn(props.folder.id));
const pictures = computed(() => (layout.value === "large" ? files.value.slice(0, MAX_PICTURES) : []));
const inside = computed(() => tree.value.foldersIn(props.folder.id).length + files.value.length);
/** Small tiles have no room for this. The color of the stick icon still shows if the folder is on a stick. */
const showsSticks = computed(() => sticks.value.length > 0 && (layout.value === "large" || !isNarrow.value));
const drag = useDraggable(() => ({ kind: "folder", item: props.folder }));
const drop = useDropTarget(() => props.folder.id);
const { isDragged } = drag;
const { isTarget } = drop;
</script>

<template>
  <div class="tile folder-tile" :class="{ dragging: isDragged, target: isTarget }" draggable="true" v-on="{ ...drag.events, ...drop.events }">
    <a :href="pageOf(folder.id)" draggable="false">
      <span class="folder-art" :class="{ pictures: pictures.length }">
        <FileArt v-for="file in pictures" :key="file.id" :file="file" small />
        <SolidIcon v-if="!pictures.length" name="folder" :size="72" />
      </span>
      <span class="label">
        <span class="name strong" :title="folder.name"><SolidIcon v-if="pictures.length" name="folder" :size="20" />{{ folder.name }}</span>
        <span class="name small muted">{{ count(inside, "item") }}<template v-if="showsSticks"> · <StickNames :place="{ kind: 'folder', id: folder.id }" short /></template></span>
      </span>
    </a>
    <StickToggles v-if="sticks.length" :place="{ kind: 'folder', id: folder.id }" :name="folder.name" menu />
  </div>
</template>

<style>
/* The menu with sticks is larger than the tile. */
.tile.folder-tile { position: relative; overflow: visible; }
.folder-tile > a { color: inherit; text-decoration: none; }
.folder-tile .label { display: block; padding-right: 48px; }
.folder-tile .strong svg { margin: -3px 6px 0 0; vertical-align: middle; color: var(--accent); }
.folder-tile.target { background: var(--accent-tint); outline: 2px solid var(--accent); }
.folder-art { display: grid; place-content: center; aspect-ratio: 4 / 3; background: var(--accent-tint); color: var(--accent); }
.folder-art.pictures { place-content: stretch; grid-template: repeat(2, minmax(0, 1fr)) / repeat(2, minmax(0, 1fr)); gap: 1px; background: var(--soft); }
.folder-art .art.small { width: 100%; height: 100%; aspect-ratio: auto; min-height: 0; }
.folder-art .art canvas { object-fit: contain; }
.folder-tile .stick-menu { position: absolute; right: 2px; bottom: 6px; }
</style>
