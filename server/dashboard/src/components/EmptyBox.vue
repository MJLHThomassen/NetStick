<script setup lang="ts">
import type { SolidIcon as IconName } from "../lib/icons.ts";
import SolidIcon from "./SolidIcon.vue";

defineProps<{ icon: IconName }>();
</script>

<template>
  <div class="empty">
    <SolidIcon :name="icon" :size="48" />
    <p><slot /></p>
  </div>
</template>

<style>
.empty { display: grid; justify-items: center; gap: var(--space-3); padding: var(--space-6) var(--space-4); border: 2px dashed var(--control); color: var(--muted); text-align: center; }
</style>
