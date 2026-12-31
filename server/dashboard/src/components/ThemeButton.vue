<script setup lang="ts">
// Choose light or dark mode, or follow the computer or phone.
import { shallowRef, useTemplateRef } from "vue";
import type { LineIcon as IconName } from "../lib/icons.ts";
import { useMenu } from "../lib/menu.ts";
import LineIcon from "./LineIcon.vue";

type Theme = "device" | "light" | "dark";

// public/theme.js reads this when the page opens. Without a value, the page follows the device.
const THEME_KEY = "netstick-theme";
const CHOICES: { theme: Theme; label: string; icon: IconName }[] = [
  { theme: "device", label: "Same as device", icon: "device" },
  { theme: "light", label: "Light", icon: "sun" },
  { theme: "dark", label: "Dark", icon: "moon" },
];

const root = document.documentElement;
const area = useTemplateRef("area");
const { isOpen, toggle, escape } = useMenu(area);
const chosen = shallowRef((root.dataset.theme ?? "device") as Theme);

function choose(theme: Theme) {
  chosen.value = theme;
  if (theme === "device") {
    delete root.dataset.theme;
    localStorage.removeItem(THEME_KEY);
  } else {
    root.dataset.theme = theme;
    localStorage.setItem(THEME_KEY, theme);
  }
  escape();
}
</script>

<template>
  <div ref="area" class="tools theme">
    <button
      type="button" class="icon" title="Light or dark mode" aria-label="Light or dark mode"
      aria-haspopup="true" :aria-expanded="isOpen" @click="toggle"
    >
      <LineIcon :name="CHOICES.find((choice) => choice.theme === chosen)!.icon" />
    </button>
    <div v-if="isOpen" class="menu" role="group" aria-label="Light or dark mode" @keydown.esc.prevent="escape">
      <button v-for="{ theme, label, icon } of CHOICES" :key="theme" type="button" :aria-pressed="theme === chosen" @click="choose(theme)">
        <LineIcon :name="icon" />{{ label }}<LineIcon v-if="theme === chosen" name="save" class="chosen" />
      </button>
    </div>
  </div>
</template>

<style>
.theme .icon[aria-expanded=true] { background: var(--soft); }
.theme .menu { width: 210px; }
.theme .menu .chosen { margin-left: auto; }
</style>
