<script setup lang="ts">
// An icon for a thing or a state. It has the color of the text around it.
import { useId } from "vue";
import { SOLID, type SolidIcon } from "../lib/icons.ts";

withDefaults(defineProps<{ name: SolidIcon; size?: number }>(), { size: 24 });
const mask = useId();
</script>

<template>
  <svg class="solid-icon" :width="size" :height="size" viewBox="0 0 40 40" aria-hidden="true">
    <mask :id="mask" maskUnits="userSpaceOnUse" x="0" y="0" width="40" height="40" v-html="SOLID[name]"></mask>
    <rect width="40" height="40" fill="currentColor" :mask="`url(#${mask})`" />
  </svg>
</template>

<style>
.solid-icon { flex: none; }
</style>
