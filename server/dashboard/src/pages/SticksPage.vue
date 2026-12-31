<script setup lang="ts">
import { computed, onBeforeUnmount, onMounted, shallowRef } from "vue";
import type { Stick } from "../../../src/types.ts";
import CableFirmware from "../components/CableFirmware.vue";
import EditBox from "../components/EditBox.vue";
import EmptyBox from "../components/EmptyBox.vue";
import SolidIcon from "../components/SolidIcon.vue";
import StickCard from "../components/StickCard.vue";
import { act, api, canUpdateFirmware, loadCableFirmware, pairCodes, startFirmwareUpdate, sticks } from "../store.ts";

// The page works without this, so an error isn't shown.
const updateCableFirmware = () => loadCableFirmware().catch(() => {});
onMounted(updateCableFirmware);
const cableTimer = setInterval(updateCableFirmware, 10_000);
onBeforeUnmount(() => clearInterval(cableTimer));
const adding = shallowRef(false);
const updatable = computed(() => sticks.value.filter(canUpdateFirmware));

function add(name: string) {
  return act(async () => {
    const { stick, pairCode } = await api<{ stick: Stick; pairCode: string }>("POST", "/api/sticks", { name });
    pairCodes.set(stick.id, pairCode);
    adding.value = false;
  });
}
</script>

<template>
  <div class="stack page">
    <div class="row">
      <h2 class="page-title">Sticks</h2>
      <span class="spacer"></span>
      <CableFirmware />
      <button v-if="updatable.length > 1" type="button" title="Update the firmware of all sticks" @click="startFirmwareUpdate(updatable)">Update all sticks</button>
      <button type="button" class="primary" @click="adding = true">Add stick</button>
    </div>
    <div v-if="sticks.length || adding" class="sticks">
      <StickCard v-for="stick in sticks" :key="stick.id" :stick="stick" />
      <article v-if="adding" class="card stick">
        <div class="band is-new">
          <SolidIcon name="usb" :size="32" />
  
        <EditBox label="Name of the new stick" value="" placeholder="Name of the stick" required maxlength="60" @save="add" @cancel="adding = false" />
        </div>
      </article>
    </div>
    <EmptyBox v-else icon="usb">You have no sticks yet. Click Add stick to add one.</EmptyBox>
  </div>
</template>

<style>
.sticks { display: grid; gap: var(--space-4); grid-template-columns: repeat(auto-fill, minmax(min(100%, 340px), 1fr)); align-items: start; }
.band > form.edit { flex: 1; }
</style>
