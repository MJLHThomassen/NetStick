<script setup lang="ts">
// The names of the sticks that have a file, a folder or the root. Many sticks show as a number.
import { computed } from "vue";
import { placeOnStick } from "../../../src/selection.ts";
import type { Place } from "../../../src/tree.ts";
import { count } from "../lib/format.ts";
import { sticks, tree } from "../store.ts";

const props = defineProps<{ place: Place; /** Never show names, for a small place. */ short?: boolean }>();
const MAX_NAMES = 2;
const names = computed(() => sticks.value.filter((stick) => placeOnStick(tree.value, stick, props.place).on).map((stick) => stick.name));
const text = computed(() => {
  if (!names.value.length) return "Not on a stick";
  if (props.short) return count(names.value.length, "stick");
  if (names.value.length <= MAX_NAMES) return names.value.join(", ");
  return names.value.length === sticks.value.length ? "All sticks" : `${names.value.length} sticks`;
});
</script>

<template>{{ text }}</template>
