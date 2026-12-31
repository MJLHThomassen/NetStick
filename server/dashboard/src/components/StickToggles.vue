<script setup lang="ts">
// A button for each stick, to put a file, a folder or the root on that stick.
import { computed } from "vue";
import type { Stick } from "../../../src/types.ts";
import { placeOnStick } from "../../../src/selection.ts";
import type { Place } from "../../../src/tree.ts";
import { assign, sticks, tree } from "../store.ts";

const props = defineProps<{ place: Place; name: string }>();

const buttons = computed(() => sticks.value.map((stick) => ({ stick, ...placeOnStick(tree.value, stick, props.place) })));

function titleOf({ stick, on, through }: { stick: Stick; on: boolean; through: string | null }): string {
  if (through) return on ? `On ${stick.name} through folder ${through}` : `Not on ${stick.name}, because folder ${through} is left out`;
  return on ? `Take off ${stick.name}` : `Put on ${stick.name}`;
}
</script>

<template>
  <div class="toggles" role="group" :aria-label="`Sticks for ${name}`">
    <button
      v-for="button in buttons" :key="button.stick.id" type="button" class="toggle" :aria-pressed="button.on"
      :disabled="button.through !== null" :title="titleOf(button)" @click="assign(button.stick, place, !button.on)"
    >{{ button.stick.name }}</button>
  </div>
</template>

<style>
.toggles { display: flex; flex-wrap: wrap; gap: var(--space-2); }
.toggle { justify-content: flex-start; gap: 0; min-height: 36px; padding: 4px 14px 4px 10px; color: var(--muted); font-size: 14px; font-weight: 400; overflow-wrap: anywhere; text-align: left; }
.toggle::before { content: "+"; flex: none; width: 20px; text-align: center; }
.toggle[aria-pressed=true] { border-color: var(--accent); background: var(--accent-tint); color: var(--accent); font-weight: 600; }
.toggle[aria-pressed=true]::before { content: "✓"; }
</style>
