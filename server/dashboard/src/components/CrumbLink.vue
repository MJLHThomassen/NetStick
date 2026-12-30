<script setup lang="ts">
// A link to a folder above this one. You can also drop files and folders on it.
import { useDropTarget } from "../lib/dragging.ts";
import { pageOf } from "../store.ts";

const props = defineProps<{ folderId: number | null; name: string }>();
const { isTarget, events } = useDropTarget(() => props.folderId);
</script>

<template>
  <a :href="pageOf(folderId)" :class="{ target: isTarget }" v-on="events">{{ name }}</a>
</template>
