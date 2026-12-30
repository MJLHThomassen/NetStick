<script setup lang="ts">
// A button for each stick, to put a folder or the root on that stick.
import { computed } from "vue";
import type { Folder, Stick } from "../../../src/types.ts";
import { placeOnStick } from "../lib/selection.ts";
import type { Place } from "../lib/tree.ts";
import { assign, sticks, tree } from "../store.ts";

/** Without a folder, the buttons are for the root. */
const props = defineProps<{ folder?: Folder }>();
const place = computed<Place>(() => (props.folder ? { kind: "folder", id: props.folder.id } : { kind: "root" }));

const buttons = computed(() => sticks.value.map((stick) => ({ stick, ...placeOnStick(tree.value, stick, place.value) })));

function titleOf({ stick, on, through }: { stick: Stick; on: boolean; through: string | null }): string {
  if (through) return on ? `On ${stick.name} through folder ${through}` : `Not on ${stick.name}, because folder ${through} is left out`;
  return on ? `Take off ${stick.name}` : `Put on ${stick.name}`;
}
</script>

<template>
  <div class="toggles" role="group" :aria-label="`Sticks for ${folder?.name ?? 'Root'}`">
    <button
      v-for="button in buttons" :key="button.stick.id" type="button" class="toggle" :aria-pressed="button.on"
      :disabled="button.through !== null" :title="titleOf(button)" @click="assign(button.stick, place, !button.on)"
    >{{ button.stick.name }}</button>
  </div>
</template>

<style>
.toggles { display: flex; flex-wrap: wrap; gap: 8px; }
.toggle { display: inline-flex; align-items: center; min-height: 36px; padding: 4px 14px 4px 10px; border-radius: 99px; font-size: 14px; color: var(--muted); overflow-wrap: anywhere; text-align: left; }
.toggle::before { content: "+"; flex: none; width: 20px; text-align: center; }
.toggle[aria-pressed=true] { border-color: var(--accent); background: color-mix(in srgb, var(--accent) 12%, var(--surface)); color: var(--accent); font-weight: 600; }
.toggle[aria-pressed=true]::before { content: "✓"; }
</style>
