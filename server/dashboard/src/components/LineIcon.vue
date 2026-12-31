<script setup lang="ts">
// An icon for an action on a button.
import { type LineIcon, LINES } from "../lib/icons.ts";

defineProps<{ name: LineIcon }>();
</script>

<template>
  <svg class="line-icon" width="20" height="20" viewBox="0 0 24 24" aria-hidden="true"><path :d="LINES[name]" /></svg>
</template>

<style>
.line-icon { flex: none; fill: none; stroke: currentColor; stroke-width: 2; stroke-linecap: round; stroke-linejoin: round; }
</style>
