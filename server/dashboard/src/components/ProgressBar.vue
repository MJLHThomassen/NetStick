<script setup lang="ts">
defineProps<{
  label: string;
  /** How full the bar is, from 0 to 1. */
  part: number;
}>();
</script>

<template>
  <div class="bar" role="progressbar" :aria-label="label" aria-valuemin="0" aria-valuemax="100" :aria-valuenow="Math.round(part * 100)">
    <i :style="{ width: `${Math.min(1, part) * 100}%` }"></i>
  </div>
</template>

<style>
.bar { height: 8px; background: var(--soft); outline: 1px solid var(--control); outline-offset: -1px; }
.bar i { display: block; height: 100%; background: var(--fill, var(--accent)); transition: width .3s; }
</style>
