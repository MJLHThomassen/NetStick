<script setup lang="ts">
// A menu to choose a time range: a few that are used a lot, or your own times.
import { computed, useTemplateRef } from "vue";
import { useMenu } from "../lib/menu.ts";
import { RANGES, type RangeName, type TimeRange } from "../lib/time-range.ts";
import LineIcon from "./LineIcon.vue";

const range = defineModel<TimeRange>({ required: true });
const area = useTemplateRef("area");
const { isOpen, toggle, escape } = useMenu(area);
const label = computed(() => RANGES.find(({ name }) => name === range.value.name)?.label ?? "Own times");

function choose(name: RangeName) {
  range.value = { name, from: "", to: "" };
  escape();
}

/** Use the times in the fields. */
function setField(field: "from" | "to", event: Event) {
  const next = { ...range.value, [field]: (event.target as HTMLInputElement).value };
  range.value = { ...next, name: next.from || next.to ? "own" : "any" };
}
</script>

<template>
  <div ref="area" class="tools time-range">
    <button type="button" :class="{ active: range.name !== 'any' }" title="Choose the time" :aria-label="`Time: ${label}`" aria-haspopup="true" :aria-expanded="isOpen" @click="toggle">{{ label }}<LineIcon name="open" /></button>
    <div v-if="isOpen" class="menu" role="group" aria-label="Time" @keydown.esc.prevent="escape">
      <button v-for="{ name, label: text } in RANGES" :key="name" type="button" :aria-pressed="range.name === name" @click="choose(name)">{{ text }}<LineIcon v-if="range.name === name" name="save" class="chosen" /></button>
      <label class="field">From<input type="datetime-local" :value="range.from" :max="range.to" @change="setField('from', $event)"></label>
      <label class="field">To<input type="datetime-local" :value="range.to" :min="range.from" @change="setField('to', $event)"></label>
    </div>
  </div>
</template>

<style>
.time-range > button { padding: 6px 10px 6px 14px; font-weight: 400; }
.time-range > button[aria-expanded=true] { background: var(--soft); }
.time-range > button.active { border-color: var(--accent); background: var(--accent-tint); color: var(--accent); font-weight: 600; }
.time-range .chosen { margin-left: auto; color: var(--accent); }
.time-range .menu { width: 280px; }
.time-range .field input { width: 100%; min-width: 0; }
.time-range .field { margin: 8px 12px; }
</style>
