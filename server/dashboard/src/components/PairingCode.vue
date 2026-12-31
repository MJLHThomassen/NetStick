<script setup lang="ts">
// The box with the pairing code, or a button to get one.
import { computed } from "vue";
import type { Stick } from "../../../src/types.ts";
import { act, newPairCode, pairCodes } from "../store.ts";

const props = defineProps<{ stick: Stick }>();
const code = computed(() => (props.stick.pairing ? pairCodes.get(props.stick.id) : undefined));
const address = location.origin;
const isLocal = /^(localhost|127\.|\[::1\])/.test(location.hostname);
</script>

<template>
  <div v-if="code" class="pairing small">
    <p>Enter this address and code on the stick:</p>
    <p class="address">{{ address }}</p>
    <p v-if="isLocal" class="warn">This address only works on this computer. Use the IP address of your server on the stick.</p>
    <strong class="code">{{ code }}</strong>
    <div class="row">
      <span class="muted">Valid for 15 minutes</span>
      <span class="spacer"></span>
      <button type="button" class="quiet" @click="pairCodes.delete(stick.id)">Hide</button>
    </div>
  </div>
  <div v-else>
    <button type="button" @click="act(() => newPairCode(stick))">{{ stick.paired ? "Pair again" : "Get pairing code" }}</button>
  </div>
</template>

<style>
.pairing { display: grid; gap: var(--space-2); padding: var(--space-3) var(--space-4); background: var(--new-tint); }
.pairing .address { font-size: 16px; font-weight: 600; overflow-wrap: anywhere; }
.pairing .code { font: 700 28px/34px var(--font-code); letter-spacing: 2px; }
</style>
