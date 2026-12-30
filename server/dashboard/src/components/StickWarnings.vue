<script setup lang="ts">
// Warnings about files that can't be on this stick.
import type { Stick } from "../../../src/types.ts";
import { count, formatBytes } from "../lib/format.ts";

defineProps<{ stick: Stick }>();
</script>

<template>
  <p v-if="stick.totalBytes !== null && stick.fileBytes > stick.totalBytes" class="warn small">
    This doesn't fit. You chose {{ formatBytes(stick.fileBytes) }}, but the stick holds {{ formatBytes(stick.totalBytes) }}.
  </p>
  <details v-if="stick.skipped.length" class="warn small">
    <summary>{{ count(stick.skipped.length, "file") }} can't be synced</summary>
    <ul>
      <li v-for="{ path, reason } in stick.skipped.slice(0, 100)" :key="path">{{ path }}: {{ reason }}</li>
    </ul>
  </details>
</template>
