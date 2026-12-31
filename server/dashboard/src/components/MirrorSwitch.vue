<script setup lang="ts">
import type { Stick } from "../../../src/types.ts";
import { updateStick } from "../store.ts";

defineProps<{ stick: Stick }>();
</script>

<template>
  <button
    type="button" class="switch" role="switch" :aria-checked="stick.mirror" :aria-label="`Mirror the whole server to ${stick.name}`"
    :title="stick.mirror ? 'Stop mirroring the whole server' : 'Mirror the whole server'" @click="updateStick(stick, { mirror: !stick.mirror })"
  ></button>
</template>

<style>
button.switch { position: relative; flex: none; width: 44px; height: 26px; min-height: 0; padding: 0; border: 2px solid var(--control); background: var(--surface); }
button.switch::before { content: ""; position: absolute; top: 3px; left: 3px; width: 16px; height: 16px; background: var(--control); transition: left .15s; }
button.switch[aria-checked=true] { border-color: var(--accent); background: var(--accent); }
button.switch[aria-checked=true]::before { left: 21px; background: var(--on-accent); }
</style>
