<script setup lang="ts">
// A button with a menu to download the newest firmware, for installing it with the cable.
import { useTemplateRef } from "vue";
import { useMenu } from "../lib/menu.ts";
import { cableFirmware, INSTALL_HELP } from "../store.ts";
import LineIcon from "./LineIcon.vue";

const area = useTemplateRef("area");
const { isOpen, toggle, hide, escape } = useMenu(area);
</script>

<template>
  <div v-if="cableFirmware" ref="area" class="tools">
    <button type="button" title="Download firmware to install with the cable" aria-haspopup="true" :aria-expanded="isOpen" @click="toggle">
      <LineIcon name="download" />Firmware<LineIcon name="open" />
    </button>
    <div v-if="isOpen" class="menu cable" role="group" aria-label="Download firmware" @keydown.esc.prevent="escape">
      <p><strong>Firmware {{ cableFirmware.version }}: Flash via USB</strong></p>
      <p class="small muted">Choose your board:</p>
      <a v-for="file in cableFirmware.files" :key="file.board" class="item" :href="file.url" download @click="hide">
        <LineIcon name="download" />{{ file.name }}
      </a>
      <p v-if="cableFirmware.files.some((file) => file.erases)" class="small">
        <strong>Copy your own files first</strong> if an “Other” or Zero board still has firmware 0.8 or older. This erases the files in the board itself.
      </p>
      <p class="small"><a :href="INSTALL_HELP" target="_blank" rel="noopener">How to install it</a></p>
    </div>
  </div>
</template>

<style>
.menu.cable { width: min(320px, calc(100vw - 24px)); }
.menu.cable p a { color: var(--accent); }
/* On a phone the button can be anywhere in the row, so put the menu under the whole row. */
@media (max-width: 560px) {
  .row:has(> .tools > .cable) { position: relative; }
  .tools:has(> .cable) { position: static; }
  .menu.cable { left: 0; right: 0; width: auto; }
}
</style>
