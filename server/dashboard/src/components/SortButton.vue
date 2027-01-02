<script setup lang="ts">
// Two buttons for the order of a list: a menu with the options, and an arrow that turns the order around.
import { computed, useTemplateRef } from "vue";
import { useMenu } from "../lib/menu.ts";
import { fileSorting, type Sorting } from "../lib/sort.ts";
import LineIcon from "./LineIcon.vue";
import SortChoices from "./SortChoices.vue";

const { sorting = fileSorting } = defineProps<{ sorting?: Sorting }>();
const { options, sort, turnSort } = sorting;
const area = useTemplateRef("area");
const { isOpen, toggle, escape } = useMenu(area);
const now = computed(() => options.find((one) => one.field === sort.value.field)!);
const direction = computed(() => (sort.value.ascending ? now.value.up : now.value.down));
</script>

<template>
  <div ref="area" class="tools sort-button">
    <button type="button" :title="`Sort by ${now.label.toLowerCase()}`" :aria-label="`Sort by ${now.label.toLowerCase()}`" aria-haspopup="true" :aria-expanded="isOpen" @click="toggle">{{ now.label }}<LineIcon name="open" /></button>
    <button type="button" class="turn" :title="direction" :aria-label="`${direction}. Turn the order around`" @click="turnSort"><LineIcon :name="sort.ascending ? 'up' : 'down'" /></button>
    <div v-if="isOpen" class="menu" role="group" aria-label="Sort by" @keydown.esc.prevent="escape"><SortChoices :sorting="sorting" /></div>
  </div>
</template>

<style>
.sort-button > button { padding: 6px 10px 6px 14px; font-weight: 400; }
.sort-button > button[aria-expanded=true] { background: var(--soft); }
.sort-button > .turn { width: 44px; margin-left: -1px; padding: 0; }
</style>
