<script setup lang="ts">
// A message with an icon, next to the thing it is about.
import SolidIcon from "./SolidIcon.vue";

defineProps<{ type: "warn" | "bad" }>();
</script>

<template>
  <div class="notice" :class="`is-${type}`">
    <SolidIcon :name="type === 'bad' ? 'cross' : 'warning'" />
    <div><slot /></div>
  </div>
</template>

<style>
.notice { display: flex; align-items: flex-start; gap: var(--space-3); padding: var(--space-3) var(--space-4); background: var(--tint); overflow-wrap: anywhere; }
.notice > svg { color: var(--line); }
.notice > div { flex: 1; min-width: 0; }
.notice ul { margin: 0; padding-left: 20px; }
</style>
