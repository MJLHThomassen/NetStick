<script setup lang="ts">
// The settings of the small screen on a stick.
import { reactive, shallowRef } from "vue";
import { SCREEN_PAGES, SCREEN_SECONDS, SCREEN_TURNS } from "../../../src/screen-settings.ts";
import type { ScreenSettings } from "../../../src/types.ts";

const props = defineProps<{ screen: ScreenSettings; save: (screen: ScreenSettings) => Promise<boolean> }>();
const emit = defineEmits<{ close: [] }>();
const form = reactive({ ...props.screen });
const busy = shallowRef(false);
const times = [...new Set([...SCREEN_SECONDS, props.screen.seconds])].sort((a, b) => a - b);

function show(page: string, isShown: boolean) {
  form.hidden = isShown ? form.hidden.filter((name) => name !== page) : [...form.hidden, page];
}

async function submit() {
  busy.value = true;
  if (await props.save({ ...form })) emit("close");
  busy.value = false;
}
</script>

<template>
  <form class="screen-form small" @submit.prevent="submit" @keydown.esc="emit('close')">
    <fieldset>
      <legend>Direction</legend>
      <div class="directions">
        <label v-for="{ turn, name, plug } in SCREEN_TURNS" :key="turn">
          <input v-model="form.turn" type="radio" name="turn" :value="turn">
          <span><strong>{{ name }}</strong><br>Plug {{ plug }}</span>
        </label>
      </div>
    </fieldset>
    <fieldset>
      <legend>Time for each page</legend>
      <div class="tabs">
        <button v-for="seconds in times" :key="seconds" type="button" :aria-pressed="form.seconds === seconds" :aria-label="`${seconds} seconds`" @click="form.seconds = seconds">{{ seconds }} s</button>
      </div>
    </fieldset>
    <fieldset>
      <legend>Pages</legend>
      <label v-for="(label, page) in SCREEN_PAGES" :key="page">
        <input type="checkbox" :checked="!form.hidden.includes(page)" @change="show(page, ($event.target as HTMLInputElement).checked)">
        {{ label }}
      </label>
    </fieldset>
    <p class="muted">The screen always shows messages, for example when something goes wrong.</p>
    <div class="row">
      <button :disabled="busy">Save</button>
      <button type="button" class="quiet" @click="emit('close')">Cancel</button>
    </div>
  </form>
</template>

<style>
.screen-form { display: grid; gap: var(--space-4); }
.screen-form fieldset { min-width: 0; margin: 0; padding: 0; border: 0; }
.screen-form legend { margin-bottom: var(--space-1); padding: 0; font-weight: 600; }
.screen-form label { display: flex; align-items: center; gap: 10px; min-height: 36px; }
.screen-form .directions { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: var(--space-2); }
.screen-form .directions label { padding: var(--space-2); border: 1px solid var(--control); cursor: pointer; }
.screen-form .directions label:has(:checked) { border-color: var(--accent); background: var(--accent-tint); }
.screen-form .directions input { width: 20px; min-height: 20px; flex: none; margin: 0; accent-color: var(--accent); }
.screen-form .tabs button { flex: 1; min-width: 0; padding: 6px 4px; }
</style>
