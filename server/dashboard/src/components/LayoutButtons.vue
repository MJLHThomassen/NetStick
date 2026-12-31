<script setup lang="ts">
// Buttons to choose how the library shows files.
import type { LineIcon as IconName } from "../lib/icons.ts";
import { type Layout, layout, setLayout } from "../store.ts";
import LineIcon from "./LineIcon.vue";

const LAYOUTS: { value: Layout; icon: IconName; label: string }[] = [
  { value: "list", icon: "list", label: "List" },
  { value: "icons", icon: "icons", label: "Icons" },
  { value: "large", icon: "large", label: "Large pictures" },
];
</script>

<template>
  <div class="tabs layouts" role="group" aria-label="Show files as">
    <button
      v-for="{ value, icon, label } in LAYOUTS" :key="value" type="button" :title="label" :aria-label="label"
      :aria-pressed="layout === value" @click="setLayout(value)"
    ><LineIcon :name="icon" /></button>
  </div>
</template>

<style>
.tabs.layouts button { min-height: var(--control-size); width: 44px; padding: 0; }
</style>
