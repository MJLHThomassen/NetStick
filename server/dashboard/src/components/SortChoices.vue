<script setup lang="ts">
// The part of a menu to choose the order of a list. Choosing the same one again turns the order around.
import { fileSorting, type Sorting } from "../lib/sort.ts";
import LineIcon from "./LineIcon.vue";

const { sorting = fileSorting } = defineProps<{ sorting?: Sorting }>();
const { options, sort, sortBy } = sorting;
</script>

<template>
  <p class="small muted">Sort by</p>
  <button v-for="{ field, label, up, down } in options" :key="field" type="button" :aria-pressed="sort.field === field" @click="sortBy(field)">
    {{ label }}
    <span v-if="sort.field === field" class="direction small">{{ sort.ascending ? up : down }}<LineIcon :name="sort.ascending ? 'up' : 'down'" /></span>
  </button>
</template>

<style>
.menu .direction { display: flex; align-items: center; gap: var(--space-2); margin-left: auto; color: var(--accent); }
.menu button[aria-pressed=true]:has(.direction) { font-weight: 600; }
</style>
