<script setup lang="ts">
// Checkboxes to choose the sticks for a file.
import { computed, shallowRef } from "vue";
import type { LibraryFile, Stick } from "../../../src/types.ts";
import { placeOnStick } from "../../../src/selection.ts";
import type { Place } from "../../../src/tree.ts";
import { assign, sticks, tree } from "../store.ts";

const props = defineProps<{ file: LibraryFile }>();
const busy = shallowRef(false);
const place = computed<Place>(() => ({ kind: "file", id: props.file.id }));
const rows = computed(() => sticks.value.map((stick) => ({ stick, ...placeOnStick(tree.value, stick, place.value) })));

async function change(event: Event, stick: Stick, on: boolean) {
  busy.value = true;
  if (!(await assign(stick, place.value, !on))) (event.target as HTMLInputElement).checked = on;
  busy.value = false;
}
</script>

<template>
  <section class="part">
    <h3>Sticks</h3>
    <p v-if="!rows.length" class="muted">You have no sticks yet. Add one on the Sticks page.</p>
    <div v-else class="checks">
      <label v-for="{ stick, on, through } in rows" :key="stick.id">
        <input type="checkbox" :checked="on" :disabled="busy || through !== null" @change="change($event, stick, on)">
        <span>
          {{ stick.name }}
          <span v-if="through" class="small muted">{{ on ? `(in ${through})` : `(${through} is left out)` }}</span>
          <span v-else-if="stick.mirror" class="small muted">(mirrors the server)</span>
        </span>
      </label>
    </div>
  </section>
</template>

<style>
.checks { display: grid; max-height: 46vh; overflow: auto; }
.checks label { display: flex; align-items: center; gap: 10px; min-height: var(--control-size); padding: 4px; overflow-wrap: anywhere; }
.checks label:hover { background: var(--soft); }
</style>
