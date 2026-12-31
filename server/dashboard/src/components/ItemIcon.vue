<script setup lang="ts">
// The icon of a folder, or of a file with this name.
import { typeOf } from "../lib/file-types.ts";
import SolidIcon from "./SolidIcon.vue";

/** Without a name, this is a folder. */
defineProps<{ file?: string }>();
</script>

<template>
  <SolidIcon class="item-icon" :class="{ 'is-folder': file === undefined }" :name="file === undefined ? 'folder' : typeOf(file).icon" />
</template>

<style>
.item-icon { color: var(--muted); }
.item-icon.is-folder { color: var(--accent); }
</style>
