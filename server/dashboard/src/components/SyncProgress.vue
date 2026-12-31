<script setup lang="ts">
// How far a stick is with downloading.
import { computed } from "vue";
import type { Progress } from "../../../src/types.ts";
import { count, formatBytes } from "../lib/format.ts";
import ProgressBar from "./ProgressBar.vue";

const props = defineProps<{ progress: Progress }>();

const details = computed(() => {
  const { files, bytes, filesDone, bytesDone } = props.progress;
  // Older firmware doesn't send how much there is to download.
  if (files === null || !bytes) return { text: `${count(filesDone, "file")} done, ${formatBytes(bytesDone)}`, part: null };
  return { text: `${filesDone} of ${count(files, "file")}, ${formatBytes(bytesDone)} of ${formatBytes(bytes)}`, part: bytesDone / bytes };
});
</script>

<template>
  <div class="sync-progress">
    <p class="name" :title="progress.path ?? undefined">{{ progress.path ? `Copying ${progress.path}` : "Syncing" }}</p>
    <ProgressBar v-if="details.part !== null" label="Sync progress" :part="details.part" />
    <p class="small muted">{{ details.text }}</p>
  </div>
</template>

<style>
.sync-progress { display: grid; gap: var(--space-1); min-width: 0; }
</style>
