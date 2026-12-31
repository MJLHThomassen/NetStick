<script setup lang="ts">
// The storage space of the server.
import { computed } from "vue";
import type { ServerStorage } from "../../../src/types.ts";
import { formatBytes } from "../lib/format.ts";
import ProgressBar from "./ProgressBar.vue";

const props = defineProps<{ storage: ServerStorage }>();
const used = computed(() => 1 - props.storage.freeBytes / props.storage.totalBytes);
</script>

<template>
  <div class="server-space small" :class="used > .9 && 'is-warn'">
    <ProgressBar label="Space used on the server" :part="used" />
    <p><strong>Server:</strong> {{ formatBytes(storage.freeBytes) }} free of {{ formatBytes(storage.totalBytes) }}<span class="muted">, your files use {{ formatBytes(storage.fileBytes) }}</span></p>
  </div>
</template>

<style>
.server-space { display: grid; gap: var(--space-1); flex: 1 1 260px; max-width: 420px; }

@media (max-width: 560px) {
  .server-space { max-width: none; }
  .server-space .bar { height: 6px; }
  .server-space .muted { display: none; }
}
</style>
