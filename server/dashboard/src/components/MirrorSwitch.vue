<script setup lang="ts">
import type { Stick } from "../../../src/types.ts";
import { updateStick } from "../store.ts";

defineProps<{ stick: Stick }>();
</script>

<template>
  <button
    type="button" class="switch" role="switch" :aria-checked="stick.mirror" :aria-label="`Mirror the whole server to ${stick.name}`"
    @click="updateStick(stick, { mirror: !stick.mirror })"
  ></button>
</template>

<style>
button.switch { position: relative; flex: none; width: 44px; height: 26px; padding: 0; border: 0; border-radius: 99px; background: light-dark(#a9b0bb, #565e6b); }
button.switch::before { content: ""; position: absolute; top: 3px; left: 3px; width: 20px; height: 20px; border-radius: 50%; background: #fff; transition: left .15s; }
button.switch[aria-checked=true] { background: light-dark(var(--accent), #3f78e0); }
button.switch[aria-checked=true]::before { left: 21px; }
</style>
