<script setup lang="ts">
// Switch between light and dark mode. Until the first click, the page follows the computer or phone.
import { computed, onBeforeUnmount, shallowRef } from "vue";
import IconButton from "./IconButton.vue";

// public/theme.js reads this when the page opens.
const THEME_KEY = "netstick-theme";

const root = document.documentElement;
const system = matchMedia("(prefers-color-scheme: dark)");
const chosen = shallowRef(root.dataset.theme);
const systemIsDark = shallowRef(system.matches);
const isDark = computed(() => (chosen.value ? chosen.value === "dark" : systemIsDark.value));

function followSystem() {
  systemIsDark.value = system.matches;
}
system.addEventListener("change", followSystem);
onBeforeUnmount(() => system.removeEventListener("change", followSystem));

function switchTheme() {
  chosen.value = isDark.value ? "light" : "dark";
  root.dataset.theme = chosen.value;
  localStorage.setItem(THEME_KEY, chosen.value);
}
</script>

<template>
  <IconButton :icon="isDark ? 'sun' : 'moon'" :label="isDark ? 'Switch to light mode' : 'Switch to dark mode'" @click="switchTheme" />
</template>
