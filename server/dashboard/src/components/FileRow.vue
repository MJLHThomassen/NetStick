<script setup lang="ts">
// A file in the library, as a row in a list.
import type { LibraryFile } from "../../../src/types.ts";
import { useDraggable } from "../lib/dragging.ts";
import { formatBytes } from "../lib/format.ts";
import { isNarrow } from "../lib/narrow.ts";
import { usesStickMenu } from "../lib/stick-menu.ts";
import FileArt from "./FileArt.vue";
import StickNames from "./StickNames.vue";
import StickToggles from "./StickToggles.vue";

const props = defineProps<{ file: LibraryFile }>();
const emit = defineEmits<{ open: [] }>();
const { isDragged, events } = useDraggable(() => ({ kind: "file", item: props.file }));
</script>

<template>
  <div class="folder file" :class="{ dragging: isDragged }" draggable="true" v-on="events">
    <a :href="`/api/files/${file.id}/content`" draggable="false" @click.prevent="emit('open')">
      <FileArt :file="file" small />
      <span class="label">
        <span class="name strong" :title="file.name">{{ file.name }}</span>
        <span class="name small muted">{{ formatBytes(file.size) }}<template v-if="!isNarrow"> · {{ new Date(file.updatedAt).toLocaleDateString() }}</template><template v-if="usesStickMenu"> · <StickNames :place="{ kind: 'file', id: file.id }" /></template></span>
      </span>
    </a>
    <StickToggles :place="{ kind: 'file', id: file.id }" :name="file.name" />
  </div>
</template>
