<script setup lang="ts">
// Choose the color behind embroidery designs.
import { COTTON, fabric, setFabric } from "../lib/fabric.ts";
</script>

<template>
  <div class="fabric-picker small">
    <button v-if="fabric !== COTTON" type="button" class="quiet" title="Back to the cotton color" @click="setFabric(COTTON)">Reset</button>
    <label title="Choose the color behind the design">
      <input type="color" aria-label="Background" :value="fabric" @input="setFabric(($event.target as HTMLInputElement).value)"><span>Background</span>
    </label>
  </div>
</template>

<style>
.fabric-picker { position: absolute; top: var(--space-2); right: var(--space-2); display: flex; align-items: center; border: 1px solid var(--control); background: var(--surface); color: var(--text); }
.fabric-picker label { display: flex; align-items: center; gap: var(--space-2); min-height: 36px; padding: 0 10px 0 6px; cursor: pointer; }
.fabric-picker input { width: 24px; min-height: 24px; height: 24px; padding: 0; border: 1px solid var(--control); border-radius: 0; background: none; cursor: pointer; }
.fabric-picker input::-webkit-color-swatch-wrapper { padding: 0; }
.fabric-picker input::-webkit-color-swatch { border: 0; border-radius: 0; }
.fabric-picker input::-moz-color-swatch { border: 0; border-radius: 0; }
@media (max-width: 560px) {
  .fabric-picker label { padding: 0 6px; }
  .fabric-picker span { display: none; }
}
.fabric-picker button { min-height: 36px; padding: 0 10px; }
</style>
