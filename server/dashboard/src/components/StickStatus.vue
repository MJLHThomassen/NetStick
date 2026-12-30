<script setup lang="ts">
// One line that says how the stick is doing, with a progress bar while it is downloading.
import { computed } from "vue";
import type { Stick } from "../../../src/types.ts";
import { ago, count, formatBytes } from "../lib/format.ts";

const props = defineProps<{ stick: Stick }>();

const status = computed(() => {
  const { paired, error, upToDate, online, lastSeenAt, progress } = props.stick;
  const lastSeen = lastSeenAt ? `, last seen ${ago(lastSeenAt)}` : "";
  if (!paired) return { text: "Not paired yet", type: "muted" };
  if (progress) return { text: "Syncing", type: "" };
  if (error) return { text: error, type: "error" };
  if (upToDate) return { text: online ? "Up to date" : `Up to date${lastSeen}`, type: "muted" };
  return { text: online ? "Waiting to sync" : `Not synced${lastSeen}`, type: "warn" };
});

const details = computed(() => {
  const { progress } = props.stick;
  if (!progress) return null;
  const { files, bytes, filesDone, bytesDone, path } = progress;
  const text = files === null || bytes === null
    ? `${count(filesDone, "file")} done, ${formatBytes(bytesDone)}`
    : `${filesDone} of ${count(files, "file")}, ${formatBytes(bytesDone)} of ${formatBytes(bytes)}`;
  // Without a value, the bar moves but doesn't show how far it is.
  return { text, path, value: bytes ? bytesDone / bytes : undefined };
});
</script>

<template>
  <div class="status">
    <p :class="status.type">{{ status.text }}</p>
    <template v-if="details">
      <progress max="1" :value="details.value" aria-label="Sync progress"></progress>
      <p class="small muted">{{ details.text }}</p>
      <p v-if="details.path" class="small muted name" :title="details.path">{{ details.path }}</p>
    </template>
  </div>
</template>

<style>
.status { min-width: 0; }
</style>
