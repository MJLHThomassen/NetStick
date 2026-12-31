<script setup lang="ts">
// Puts the newest firmware on a board that is plugged into this computer.
import { computed, onBeforeUnmount, onMounted, shallowRef } from "vue";
import type { CableFirmware } from "../../../src/types.ts";
import { chooseBoard, flash, hasUsb } from "../lib/flash.ts";
import { httpsPort, INSTALL_HELP } from "../store.ts";
import BaseDialog from "./BaseDialog.vue";
import LineIcon from "./LineIcon.vue";
import NoticeBox from "./NoticeBox.vue";
import ProgressBar from "./ProgressBar.vue";
import SolidIcon from "./SolidIcon.vue";

const props = defineProps<{ firmware: CableFirmware }>();
const emit = defineEmits<{ close: [] }>();

// Keep the same firmware while the window is open, also if there is a new release.
const { version, files } = props.firmware;
const file = shallowRef(files[0]!);
const state = shallowRef<"start" | "busy" | "done">("start");
const problem = shallowRef("");
const part = shallowRef(0);
const percent = computed(() => Math.floor(part.value * 100));
const isSecure = isSecureContext;
const securePage = computed(() => httpsPort.value && `https://${location.hostname}:${httpsPort.value}/#sticks/flash`);

async function start() {
  problem.value = "";
  try {
    const board = await chooseBoard();
    if (!board) return;
    part.value = 0;
    state.value = "busy";
    const response = await fetch(`/api/firmware/${file.value.board}`);
    if (!response.ok) throw new Error((await response.json()).error);
    await flash(board, new Uint8Array(await response.arrayBuffer()), file.value.flashMb, (done) => (part.value = done));
    state.value = "done";
  } catch (error) {
    problem.value = (error as Error).message;
    state.value = "start";
  }
}

/** Close the window, but not while the firmware is being written. */
function close() {
  if (state.value !== "busy") emit("close");
}

/** Let the browser ask before leaving the page while the firmware is being written. */
function askToStay(event: BeforeUnloadEvent) {
  if (state.value === "busy") event.preventDefault();
}
onMounted(() => addEventListener("beforeunload", askToStay));
onBeforeUnmount(() => removeEventListener("beforeunload", askToStay));
</script>

<template>
  <BaseDialog label="Flash a stick via USB" @close="close">
    <h2>Flash a stick via USB</h2>
    <template v-if="!hasUsb()">
      <p>This browser can't use USB devices. Open the dashboard on a computer in Chrome, Edge or Firefox.</p>
      <p>You can also download the firmware and <a :href="INSTALL_HELP" target="_blank" rel="noopener">install it yourself</a>.</p>
      <label class="stack tight">Board
        <select v-model="file"><option v-for="one in files" :key="one.board" :value="one">{{ one.name }}</option></select>
      </label>
      <div class="row">
        <a class="button" :href="file.url" download><LineIcon name="download" />Download file</a>
        <span class="spacer"></span>
        <button type="button" @click="close">Close</button>
      </div>
    </template>
    <template v-else-if="!isSecure">
      <template v-if="securePage">
        <p>Browsers only allow USB on a secure page. Your server has one, but it made the certificate itself, so your browser shows a warning first.</p>
        <ol class="flash">
          <li>Click <strong>Open secure page</strong>.</li>
          <li>At the warning, choose <strong>Advanced</strong> and then <strong>Proceed</strong> or <strong>Continue</strong>.</li>
        </ol>
        <p class="small muted">You stay signed in. The browser can show the warning again after some time.</p>
      </template>
      <p v-else>Browsers only allow USB on a secure page. Open the dashboard with an address that starts with https.</p>
      <div class="row">
        <a class="button" :href="INSTALL_HELP" target="_blank" rel="noopener">Install it yourself</a>
        <span class="spacer"></span>
        <button type="button" @click="close">Cancel</button>
        <a v-if="securePage" class="button primary" :href="securePage" target="_blank" rel="noopener" @click="close">Open secure page<LineIcon name="visit" /></a>
      </div>
    </template>
    <template v-else-if="state === 'start'">
      <NoticeBox v-if="problem" type="bad">{{ problem }}</NoticeBox>
      <p>This puts firmware {{ version }} on the board. A stick that you already use keeps its Wi-Fi, server, name and files.</p>
      <label class="stack tight">Board
        <select v-model="file"><option v-for="one in files" :key="one.board" :value="one">{{ one.name }}</option></select>
      </label>
      <ol class="flash">
        <li>Hold the BOOT button of the board while you plug it into this computer. On the T-Dongle-S3 it's the only button.</li>
        <li>Click <strong>{{ problem ? "Try again" : "Connect" }}</strong> and choose <strong>USB JTAG/serial debug unit</strong> in the list.</li>
      </ol>
      <div class="row">
        <a class="button" :href="file.url" download><LineIcon name="download" />Download file</a>
        <span class="spacer"></span>
        <button type="button" @click="close">Cancel</button>
        <button type="button" class="primary" @click="start">{{ problem ? "Try again" : "Connect" }}</button>
      </div>
    </template>
    <template v-else-if="state === 'busy'">
      <div class="flashing is-warn stack tight">
        <strong>Installing firmware {{ version }}</strong>
        <ProgressBar label="Firmware progress" :part="part" />
        <span class="small">{{ percent }}%. Don't unplug the board.</span>
      </div>
      <p class="small muted">{{ file.name }}</p>
    </template>
    <template v-else>
      <div class="flashing is-good row" role="status"><SolidIcon name="check" /><strong>Firmware {{ version }} is on the stick</strong></div>
      <p>Unplug the stick and plug it in again to start it.</p>
      <p>Is it a new stick? Then connect your phone to its Wi-Fi network, which starts with "NetStick", to set it up.</p>
      <div class="row">
        <button type="button" @click="state = 'start'">Flash another stick</button>
        <span class="spacer"></span>
        <button type="button" class="primary" @click="close">Done</button>
      </div>
    </template>
  </BaseDialog>
</template>

<style>
.stack.tight { gap: var(--space-2); }
.flash { display: grid; gap: var(--space-3); margin: 0; padding-left: 22px; }
.flashing { padding: var(--space-4); background: var(--tint); }
.flashing > svg { color: var(--line); }
dialog p a { color: var(--accent); }
dialog select { width: 100%; min-height: var(--control-size); padding: 6px 12px; border: 1px solid var(--control); border-radius: 0; background: var(--surface); color: var(--text); font: 400 16px/1.4 var(--font-text); }
</style>
