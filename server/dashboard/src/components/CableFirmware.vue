<script setup lang="ts">
// A button to put the newest firmware on a stick with the USB plug.
import { shallowRef } from "vue";
import { isNarrow } from "../lib/narrow.ts";
import { cableFirmware } from "../store.ts";
import FlashDialog from "./FlashDialog.vue";
import SolidIcon from "./SolidIcon.vue";

const isOpen = shallowRef(false);
// The link to the secure page opens the window right away. Not again after a reload.
if (location.hash === "#sticks/flash") {
  isOpen.value = true;
  history.replaceState(null, "", "#sticks");
}
</script>

<template>
  <template v-if="cableFirmware">
    <button type="button" title="Put the newest firmware on a stick with the USB plug" aria-label="Flash via USB" :class="isNarrow && 'icon'" @click="isOpen = true">
      <SolidIcon name="usb" :size="20" /><template v-if="!isNarrow">Flash via USB</template>
    </button>
    <FlashDialog v-if="isOpen" :firmware="cableFirmware" @close="isOpen = false" />
  </template>
</template>
