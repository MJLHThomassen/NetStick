<script setup lang="ts">
// Plays how a design is sewn, stitch by stitch.
import { computed, onBeforeUnmount, shallowRef } from "vue";
import { isNarrow } from "../lib/narrow.ts";
import IconButton from "./IconButton.vue";
import LineIcon from "./LineIcon.vue";

const props = defineProps<{ stitches: number }>();
/** Number of stitches that are sewn. */
const sewn = defineModel<number>({ required: true });
const PLAY_MS = 10000;

const isPlaying = shallowRef(false);
const label = computed(() => {
  const all = props.stitches.toLocaleString("en");
  return sewn.value === props.stitches ? `${all} stitches` : `${sewn.value.toLocaleString("en")} of ${all}`;
});

let frame = 0;
function step(now: number, last = now) {
  sewn.value = Math.min(props.stitches, sewn.value + Math.ceil((props.stitches * (now - last)) / PLAY_MS));
  if (sewn.value === props.stitches) isPlaying.value = false;
  else frame = requestAnimationFrame((next) => step(next, now));
}

function stop() {
  cancelAnimationFrame(frame);
  isPlaying.value = false;
}
onBeforeUnmount(stop);

function play() {
  if (sewn.value === props.stitches) sewn.value = 0;
  isPlaying.value = true;
  frame = requestAnimationFrame((now) => step(now));
}

/** Go some stitches forward, or back with a negative number. */
function move(count: number) {
  stop();
  sewn.value = Math.min(props.stitches, Math.max(0, sewn.value + count));
}

function slide(event: Event) {
  stop();
  sewn.value = Number((event.target as HTMLInputElement).value);
}
</script>

<template>
  <div class="player">
    <button type="button" :title="isPlaying ? 'Pause' : 'Play the sewing'" :aria-label="isPlaying ? 'Pause' : 'Play the sewing'" @click="isPlaying ? stop() : play()">
      <LineIcon :name="isPlaying ? 'pause' : 'play'" />
    </button>
    <IconButton v-if="!isNarrow" icon="back" label="One stitch back" :disabled="sewn === 0" @click="move(-1)" />
    <input
      type="range" min="0" :max="stitches" :value="sewn" :style="{ '--part': sewn / stitches }"
      title="Stitches sewn so far" aria-label="Stitches sewn so far" :aria-valuetext="label" @input="slide"
    >
    <IconButton v-if="!isNarrow" icon="forward" label="One stitch forward" :disabled="sewn === stitches" @click="move(1)" />
    <span class="small">{{ label }}</span>
  </div>
</template>

<style>
.player { display: flex; align-items: center; gap: var(--space-3); }
.player button { flex: none; width: var(--control-size); padding: 0; }
.player button.icon { margin: 0 calc(-1 * var(--space-2)); }
.player span { flex: none; min-width: 112px; text-align: right; font-variant-numeric: tabular-nums; }
.player input[type=range] { flex: 1; min-width: 0; appearance: none; padding: 0; border: 0; background: none; cursor: pointer; }
.player input::-webkit-slider-runnable-track { height: 8px; background: linear-gradient(to right, var(--accent) calc(var(--part) * 100%), var(--soft) 0); outline: 1px solid var(--control); outline-offset: -1px; }
.player input::-webkit-slider-thumb { appearance: none; width: 12px; height: 24px; margin-top: -8px; background: var(--accent); border: 0; border-radius: 0; }
.player input::-moz-range-track { height: 8px; background: var(--soft); outline: 1px solid var(--control); outline-offset: -1px; }
.player input::-moz-range-progress { height: 8px; background: var(--accent); }
.player input::-moz-range-thumb { width: 12px; height: 24px; background: var(--accent); border: 0; border-radius: 0; }

@media (max-width: 560px) {
  .player { flex-wrap: wrap; }
  .player span { flex-basis: 100%; text-align: left; }
}
</style>
