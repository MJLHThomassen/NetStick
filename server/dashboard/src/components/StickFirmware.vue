<script setup lang="ts">
// New firmware for a stick, and how far its update is.
import { computed } from "vue";
import type { Stick } from "../../../src/types.ts";
import { formatBytes } from "../lib/format.ts";
import { act, api, INSTALL_HELP, startFirmwareUpdate } from "../store.ts";
import LineIcon from "./LineIcon.vue";
import NoticeBox from "./NoticeBox.vue";
import ProgressBar from "./ProgressBar.vue";

const props = defineProps<{ stick: Stick }>();
const update = computed(() => props.stick.firmwareUpdate);
const stop = () => api("DELETE", `/api/sticks/${props.stick.id}/firmware`);
const cancel = () => act(stop, "Update cancelled");
const hide = () => act(stop);
</script>

<template>
  <div v-if="update && update.state !== 'failed'" class="firmware is-warn">
    <template v-if="update.state === 'copying'">
      <p><strong>Copying firmware {{ update.version }}</strong></p>
      <ProgressBar label="Firmware progress" :part="update.bytesDone / update.size" />
      <p class="small">{{ formatBytes(update.bytesDone) }} of {{ formatBytes(update.size) }}. Your machine can keep using the drive.</p>
    </template>
    <template v-else-if="update.state === 'waiting'">
      <p><strong>Firmware {{ update.version }} is ready</strong></p>
      <p class="small">The stick restarts when your machine hasn't used the drive for 1 minute.</p>
    </template>
    <template v-else-if="update.isLate">
      <p><strong>The stick didn't come back yet</strong></p>
      <p class="small">It restarted to install firmware {{ update.version }}. Check if it is turned on.</p>
    </template>
    <template v-else>
      <p><strong>Installing firmware {{ update.version }}</strong></p>
      <p class="small">The stick restarts now. This takes a few minutes. Leave it plugged in.</p>
    </template>
    <div v-if="update.state !== 'restarting' || update.isLate">
      <button type="button" :aria-label="`Cancel the firmware update of ${stick.name}`" @click="cancel">Cancel</button>
    </div>
  </div>
  <template v-else>
    <NoticeBox v-if="update" type="bad">
      <strong>Firmware {{ update.version }} was not installed.</strong> {{ update.error }}
      <br>
      <button type="button" class="hide" :aria-label="`Hide the failed firmware update of ${stick.name}`" @click="hide">Hide</button>
    </NoticeBox>
    <div v-if="stick.newFirmware" class="firmware is-new">
      <p v-if="!update"><strong>Firmware {{ stick.newFirmware.version }} is available</strong></p>
      <template v-if="stick.newFirmware.needsCable">
        <p class="small">
          You have to install this one with the cable. After that, updates work from here.
          <template v-if="!stick.newFirmware.cableFile">Download it with the Firmware button at the top.</template>
          <a :href="INSTALL_HELP" target="_blank" rel="noopener">How to install it</a>
        </p>
        <div v-if="stick.newFirmware.cableFile">
          <a class="button" :href="stick.newFirmware.cableFile" download :aria-label="`Download firmware ${stick.newFirmware.version} for ${stick.name}`"><LineIcon name="download" />Download</a>
        </div>
      </template>
      <div v-else class="row">
        <button type="button" :disabled="!stick.online" :aria-label="`${update ? 'Try again to update' : 'Update'} the firmware of ${stick.name}`" @click="startFirmwareUpdate([stick])">
          {{ update ? "Try again" : "Update" }}
        </button>
        <span v-if="!stick.online" class="small">Turn on the stick to update it.</span>
      </div>
      <details v-if="stick.newFirmware.notes.length">
        <summary>What's new</summary>
        <div v-for="{ version, text } in stick.newFirmware.notes" :key="version" class="small notes">
          <strong v-if="stick.newFirmware.notes.length > 1">{{ version }}</strong>
          <p>{{ text }}</p>
        </div>
      </details>
    </div>
  </template>
</template>

<style>
.firmware { display: grid; grid-template-columns: minmax(0, 1fr); gap: var(--space-2); padding: var(--space-3) var(--space-4); background: var(--tint); }
.notice .hide { margin-top: var(--space-2); }
.firmware p a { color: var(--accent); }
.firmware summary { cursor: pointer; }
.firmware .notes { margin-top: var(--space-2); }
.firmware .notes p { white-space: pre-line; }
</style>
