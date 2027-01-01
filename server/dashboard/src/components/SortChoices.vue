<script setup lang="ts">
// The part of a menu to choose the order of files. Choosing the same one again turns the order around.
import { sort, sortBy, SORTS } from "../lib/sort.ts";
import LineIcon from "./LineIcon.vue";
</script>

<template>
  <p class="small muted">Sort by</p>
  <button v-for="{ field, label, up, down } in SORTS" :key="field" type="button" :aria-pressed="sort.field === field" @click="sortBy(field)">
    {{ label }}
    <span v-if="sort.field === field" class="direction small">{{ sort.ascending ? up : down }}<LineIcon :name="sort.ascending ? 'up' : 'down'" /></span>
  </button>
</template>

<style>
.menu .direction { display: flex; align-items: center; gap: var(--space-2); margin-left: auto; color: var(--accent); }
.menu button[aria-pressed=true]:has(.direction) { font-weight: 600; }
</style>
