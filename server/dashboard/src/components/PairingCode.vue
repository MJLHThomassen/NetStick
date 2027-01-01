<script setup lang="ts">
// The box with the pairing code. A new stick gets a button to ask for one.
import { computed } from "vue";
import type { Stick } from "../../../src/types.ts";
import { isMock } from "../lib/stick-state.ts";
import { act, newPairCode, pairCodes, stickServer } from "../store.ts";
import CopyButton from "./CopyButton.vue";
import MockStick from "./MockStick.vue";

const props = defineProps<{ stick: Stick }>();
const code = computed(() => (props.stick.pairing ? pairCodes.get(props.stick.id) : undefined));
const isLocal = /^(localhost|127\.|\[::1\])/.test(location.hostname);
</script>

<template>
  <div v-if="code" class="pairing small">
    <p>Enter this address and code on the stick:</p>
    <div class="copy-row">
      <span class="address">{{ stickServer }}</span>
      <CopyButton :text="stickServer" label="Copy the address" />
    </div>
    <p v-if="isLocal" class="warn">This address only works on this computer. Use the IP address of your server on the stick.</p>
    <div class="copy-row">
      <strong class="code">{{ code }}</strong>
      <CopyButton :text="code" label="Copy the pairing code" />
    </div>
    <div class="row">
      <span class="muted">Valid for 15 minutes</span>
      <span class="spacer"></span>
      <button type="button" class="quiet" :aria-label="`Hide the pairing code for ${stick.name}`" @click="pairCodes.delete(stick.id)">Hide</button>
    </div>
    <MockStick v-if="!stick.board || isMock(stick)" :stick="stick" :code="code" />
  </div>
  <div v-else-if="!stick.paired" class="stack">
    <p v-if="stick.lastSeenAt">This stick was disconnected on its own page. Its files are still on it. Pair it again to sync them.</p>
    <button type="button" :aria-label="`Get pairing code for ${stick.name}`" @click="act(() => newPairCode(stick))">{{ stick.lastSeenAt ? "Pair again" : "Get pairing code" }}</button>
  </div>
</template>

<style>
.pairing { display: grid; gap: var(--space-2); padding: var(--space-3) var(--space-4); background: var(--new-tint); }
.pairing .copy-row { display: flex; align-items: center; justify-content: space-between; gap: var(--space-2); }
.pairing .address { font-size: 16px; font-weight: 600; overflow-wrap: anywhere; }
.pairing .code { font: 700 24px/32px var(--font-code); letter-spacing: 1px; white-space: nowrap; }
</style>
