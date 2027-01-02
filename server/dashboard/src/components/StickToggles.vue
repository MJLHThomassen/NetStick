<script setup lang="ts">
// Puts a file, a folder or the root on sticks. There is a button for each stick, or one menu on a phone or with many sticks.
import { computed, useTemplateRef } from "vue";
import type { Stick } from "../../../src/types.ts";
import { placeOnStick } from "../../../src/selection.ts";
import type { Place } from "../../../src/tree.ts";
import { useMenu } from "../lib/menu.ts";
import { usesStickMenu } from "../lib/stick-menu.ts";
import { assign, sticks, toggleOnStick, tree } from "../store.ts";
import SolidIcon from "./SolidIcon.vue";

const props = defineProps<{ place: Place; name: string; /** Always use the menu. */ menu?: boolean }>();

const buttons = computed(() => sticks.value.map((stick) => ({ stick, ...placeOnStick(tree.value, stick, props.place) })));
const isOnAny = computed(() => buttons.value.some((button) => button.on));
const area = useTemplateRef("area");
const { isOpen, toggle, escape } = useMenu(area);

interface Button {
  stick: Stick;
  on: boolean;
  through: string | null;
}

/** A folder follows the folder that it is in. A single file can always be changed. */
const isLocked = ({ through }: Button) => through !== null && props.place.kind !== "file";

function change({ stick, on }: Button) {
  if (props.place.kind === "file") toggleOnStick(stick.id, props.place);
  else void assign(stick, props.place, !on);
}

function titleOf(button: Button): string {
  const { stick, on, through } = button;
  if (through && isLocked(button)) return on ? `On ${stick.name} through folder ${through}` : `Not on ${stick.name}, because folder ${through} is left out`;
  return on ? `Take off ${stick.name}` : `Put on ${stick.name}`;
}
</script>

<template>
  <div v-if="menu || usesStickMenu" ref="area" class="tools stick-menu">
    <button
      type="button" class="icon" :class="isOnAny && 'on'" :title="`Sticks for ${name}`" :aria-label="`Sticks for ${name}`"
      aria-haspopup="true" :aria-expanded="isOpen" @click="toggle"
    ><SolidIcon name="usb" :size="24" /></button>
    <div v-if="isOpen" class="menu" role="group" :aria-label="`Sticks for ${name}`" @keydown.esc.prevent="escape">
      <p class="small muted">Put on</p>
      <div class="places"><label v-for="button in buttons" :key="button.stick.id" class="item">
        <input type="checkbox" :checked="button.on" :disabled="isLocked(button)" @change="change(button)">
        <span>{{ button.stick.name }}<span v-if="button.through" class="small muted through">{{ button.on ? "Through" : "Left out with" }} folder {{ button.through }}</span></span>
      </label></div>
    </div>
  </div>
  <div v-else class="toggles" role="group" :aria-label="`Sticks for ${name}`">
    <button
      v-for="button in buttons" :key="button.stick.id" type="button" class="toggle" :aria-pressed="button.on"
      :disabled="isLocked(button)" :title="titleOf(button)" @click="change(button)"
    >{{ button.stick.name }}</button>
  </div>
</template>

<style>
.toggles { display: flex; flex-wrap: wrap; gap: var(--space-2); }
.toggle { justify-content: flex-start; gap: 0; min-height: 36px; padding: 4px 14px 4px 10px; color: var(--muted); font-size: 14px; font-weight: 400; overflow-wrap: anywhere; text-align: left; }
.toggle::before { content: "+"; flex: none; width: 20px; text-align: center; }
.toggle[aria-pressed=true] { border-color: var(--accent); background: var(--accent-tint); color: var(--accent); font-weight: 600; }
.toggle[aria-pressed=true]::before { content: "✓"; }
.stick-menu .icon.on { color: var(--accent); }
.stick-menu .icon[aria-expanded=true] { background: var(--accent-tint); }
.stick-menu .menu { width: 230px; }
/* Half a row shows that there is more. */
.stick-menu .places { max-height: 286px; }
.stick-menu .item { cursor: pointer; }
.stick-menu .through { display: block; }
</style>
