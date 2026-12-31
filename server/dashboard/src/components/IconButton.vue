<script setup lang="ts">
import type { LineIcon as IconName } from "../lib/icons.ts";
import LineIcon from "./LineIcon.vue";

defineProps<{ icon: IconName; label: string }>();
</script>

<template>
  <button type="button" class="icon" :class="icon" :title="label" :aria-label="label">
    <LineIcon :name="icon" />
  </button>
</template>

<style>
button.icon { display: inline-grid; flex: none; width: var(--control-size); padding: 0; border: 0; background: none; color: var(--muted); }
button.icon:hover { background: color-mix(in srgb, currentColor 14%, transparent); }
button.icon.delete { color: var(--bad); }
button.icon.save { color: var(--good); }
</style>
