<script setup lang="ts">
import { type LineIcon, LINES } from "../lib/icons.ts";

defineProps<{ icon: LineIcon; label: string }>();
</script>

<template>
  <button type="button" class="icon" :class="icon" :title="label" :aria-label="label">
    <svg width="20" height="20" viewBox="0 0 24 24" aria-hidden="true"><path :d="LINES[icon]" /></svg>
  </button>
</template>

<style>
button.icon { display: inline-grid; flex: none; width: var(--control-size); padding: 0; border: 0; background: none; color: var(--muted); }
button.icon:hover { background: color-mix(in srgb, currentColor 14%, transparent); }
button.icon svg { fill: none; stroke: currentColor; stroke-width: 2; stroke-linecap: round; stroke-linejoin: round; }
button.icon.delete { color: var(--bad); }
button.icon.save { color: var(--good); }
</style>
