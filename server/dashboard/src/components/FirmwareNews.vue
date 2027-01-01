<script setup lang="ts">
// New firmware for the sticks. It is in the library until the sticks are updated.
import { computed } from "vue";
import { count } from "../lib/format.ts";
import { canUpdateFirmware, startFirmwareUpdate, sticksWithOldFirmware } from "../store.ts";

const newest = computed(() => sticksWithOldFirmware.value[0]?.newFirmware);
const ready = computed(() => sticksWithOldFirmware.value.filter(canUpdateFirmware));
const names = computed(() => {
  const all = sticksWithOldFirmware.value;
  return all.length > 3 ? count(all.length, "stick") : all.map(({ name }) => name).join(", ");
});
</script>

<template>
  <section v-if="newest" class="firmware-news is-new">
    <div>
      <h2>Firmware {{ newest.version }} for your {{ sticksWithOldFirmware.length === 1 ? "stick" : "sticks" }}</h2>
      <p>{{ names }}. <a href="#changelog/firmware">What's new</a></p>
    </div>
    <span class="spacer"></span>
    <button v-if="ready.length" type="button" class="primary" @click="startFirmwareUpdate(ready)">{{ ready.length > 1 ? `Update ${ready.length} sticks` : "Update" }}</button>
    <span v-else class="small">Turn on the stick to update it.</span>
  </section>
</template>

<style>
.firmware-news { display: flex; flex-wrap: wrap; align-items: center; gap: var(--space-3); padding: var(--space-3) var(--space-4); background: var(--tint); }
.firmware-news a { color: var(--accent); }
</style>
