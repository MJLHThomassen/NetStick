<script setup lang="ts">
// The settings on the stick itself. Its own page has the same settings.
import { computed, nextTick, shallowRef, useTemplateRef } from "vue";
import { SCREEN_PAGES, SCREEN_TURNS } from "../../../src/screen-settings.ts";
import type { Stick, StickDevice } from "../../../src/types.ts";
import { addressOf } from "../lib/stick-state.ts";
import { changeDevice, openStick } from "../store.ts";
import EditableText from "./EditableText.vue";
import IconButton from "./IconButton.vue";
import ScreenForm from "./ScreenForm.vue";

const props = defineProps<{ stick: Stick; device: StickDevice }>();
const editing = shallowRef(false);
const pencil = useTemplateRef("pencil");

/** Describe the screen settings, for example "Wide, 5 seconds, 6 of 7 pages". */
const screenText = computed(() => {
  const { turn, seconds, hidden } = props.device.screen!;
  const pages = Object.keys(SCREEN_PAGES);
  const shown = pages.filter((page) => !hidden.includes(page)).length;
  const direction = SCREEN_TURNS.find((other) => other.turn === turn)!;
  return `${direction.name}, ${seconds} seconds, ${shown === pages.length ? "all" : `${shown} of ${pages.length}`} pages`;
});

async function stopEditing() {
  editing.value = false;
  await nextTick();
  (pencil.value?.$el as HTMLElement | undefined)?.focus();
}
</script>

<template>
  <div class="base">
    <div class="small muted">Address</div>
    <EditableText
      :action="`Change the address of ${stick.name}`" label="Name in the address" :value="device.hostname" placeholder="Standard name" maxlength="32"
      autocapitalize="none" spellcheck="false" :save="(hostname) => changeDevice(stick, { hostname }, 'Address changed. The stick restarts now.')"
    >
      <span v-if="device.port">
        <a :href="`http://${addressOf(device)}`" target="_blank" :title="`Open the page of ${stick.name}`" @click.exact.prevent="openStick(stick, addressOf(device))">{{ addressOf(device) }}</a><br>
        <span class="small muted">{{ device.hostname }}, only on the computer with the mock stick</span>
      </span>
      <span v-else>
        <a :href="`http://${device.hostname}.local`" target="_blank" :title="`Open the page of ${stick.name}`" @click.exact.prevent="openStick(stick, `${device.hostname}.local`)">{{ device.hostname }}.local</a><br>
        <a class="small" :href="`http://${device.ip}`" target="_blank" :title="`Open the page of ${stick.name}`" @click.exact.prevent="openStick(stick, device.ip)">{{ device.ip }}</a>
      </span>
    </EditableText>
    <p class="small muted hint">Use letters, numbers and dashes. Leave it empty for the standard name. The stick restarts after this.</p>
  </div>
  <div v-if="device.screen">
    <div class="small muted">Screen</div>
    <ScreenForm
      v-if="editing" :screen="device.screen" :save="(screen) => changeDevice(stick, { screen }, 'Screen changed')" @close="stopEditing"
    />
    <div v-else class="editable">
      <span>{{ screenText }}</span>
      <IconButton ref="pencil" icon="rename" :label="`Change the screen of ${stick.name}`" @click="editing = true" />
    </div>
  </div>
</template>

<style>
.base .editable a { color: var(--accent); }
</style>
