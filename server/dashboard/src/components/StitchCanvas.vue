<script setup lang="ts">
// The drawing of an embroidery design. Zoom with the wheel, two fingers or the buttons, and drag to move it.
import { onBeforeUnmount, onMounted, reactive, shallowRef, useTemplateRef, watch } from "vue";
import { fabric } from "../lib/fabric.ts";
import { isNarrow } from "../lib/narrow.ts";
import type { Preview } from "../lib/previews.ts";
import FabricPicker from "./FabricPicker.vue";
import IconButton from "./IconButton.vue";

const props = defineProps<{ drawing: Preview; sewn: number; label: string }>();
const MAX_ZOOM = 30;
const BUTTON_STEP = 1.5;

const canvas = useTemplateRef("canvas");
/** The size of the canvas in pixels of the screen. */
const size = shallowRef({ width: 0, height: 0 });
/** How far the design is zoomed in, and how far it is moved in pixels of the canvas. */
const view = reactive({ zoom: 1, x: 0, y: 0 });

const observer = new ResizeObserver(() => {
  const { clientWidth, clientHeight } = canvas.value!;
  size.value = { width: Math.round(clientWidth * devicePixelRatio), height: Math.round(clientHeight * devicePixelRatio) };
  reset();
});
onMounted(() => observer.observe(canvas.value!));
onBeforeUnmount(() => observer.disconnect());

watch([size, view, () => props.sewn], () => {
  const { width, height } = size.value;
  if (!width || !height) return;
  if (canvas.value!.width !== width) canvas.value!.width = width;
  if (canvas.value!.height !== height) canvas.value!.height = height;
  props.drawing.draw(canvas.value!, { stitches: props.sewn, showNeedle: !isNarrow.value, ...view });
}, { flush: "post" });

function reset() {
  Object.assign(view, { zoom: 1, x: 0, y: 0 });
}

/** Move the design, but keep it in the picture. */
function moveTo(x: number, y: number) {
  view.x = Math.min(0, Math.max(size.value.width * (1 - view.zoom), x));
  view.y = Math.min(0, Math.max(size.value.height * (1 - view.zoom), y));
}

/** Zoom in or out, and keep the given point of the canvas in the same place. */
function zoomBy(factor: number, x = size.value.width / 2, y = size.value.height / 2) {
  const before = view.zoom;
  view.zoom = Math.min(MAX_ZOOM, Math.max(1, before * factor));
  const change = view.zoom / before;
  moveTo(x - (x - view.x) * change, y - (y - view.y) * change);
}

/** Get the place of a mouse or finger on the canvas. */
function placeOf(event: MouseEvent) {
  const { left, top } = canvas.value!.getBoundingClientRect();
  return { x: (event.clientX - left) * devicePixelRatio, y: (event.clientY - top) * devicePixelRatio };
}

function wheel(event: WheelEvent) {
  const { x, y } = placeOf(event);
  // Some browsers give lines and not pixels.
  const distance = event.deltaMode === WheelEvent.DOM_DELTA_LINE ? event.deltaY * 30 : event.deltaY;
  zoomBy(2 ** (-distance / 300), x, y);
}

/** The mouse or the fingers that are down now. */
const pointers = new Map<number, { x: number; y: number }>();

/** Get the middle of the pointers, and the distance between the first two. */
function measure() {
  const [first, second = first] = [...pointers.values()];
  return {
    x: (first!.x + second!.x) / 2, y: (first!.y + second!.y) / 2,
    distance: Math.hypot(first!.x - second!.x, first!.y - second!.y),
  };
}

function pointerDown(event: PointerEvent) {
  if (event.button) return;
  canvas.value!.setPointerCapture(event.pointerId);
  pointers.set(event.pointerId, placeOf(event));
}

function pointerMove(event: PointerEvent) {
  if (!pointers.has(event.pointerId)) return;
  const before = measure();
  pointers.set(event.pointerId, placeOf(event));
  const now = measure();
  moveTo(view.x + now.x - before.x, view.y + now.y - before.y);
  if (before.distance && now.distance) zoomBy(now.distance / before.distance, now.x, now.y);
}

const pointerUp = (event: PointerEvent) => pointers.delete(event.pointerId);
</script>

<template>
  <div class="preview light stitches" :class="{ zoomed: view.zoom > 1 }" :style="{ background: fabric }">
    <canvas
      ref="canvas" role="img" :aria-label="label" @wheel.prevent="wheel" @pointerdown="pointerDown" @pointermove="pointerMove"
      @pointerup="pointerUp" @pointercancel="pointerUp"
    ></canvas>
    <FabricPicker />
    <div class="zoom">
      <button v-if="view.zoom > 1" type="button" class="quiet small" title="Show the whole design" @click="reset">Fit</button>
      <template v-if="!isNarrow">
        <IconButton icon="minus" label="Zoom out" :disabled="view.zoom === 1" @click="zoomBy(1 / BUTTON_STEP)" />
        <IconButton icon="plus" label="Zoom in" :disabled="view.zoom === MAX_ZOOM" @click="zoomBy(BUTTON_STEP)" />
      </template>
    </div>
  </div>
</template>

<style>
.preview.stitches { overflow: hidden; }
/* One finger still scrolls the page, until the design is zoomed in. */
.stitches canvas { width: 100%; touch-action: pan-y; user-select: none; }
.stitches.zoomed canvas { cursor: grab; touch-action: none; }
.stitches.zoomed canvas:active { cursor: grabbing; }
.on-page .stitches canvas { aspect-ratio: 4 / 3; }
.zoom { position: absolute; right: var(--space-2); bottom: var(--space-2); display: flex; background: var(--surface); color: var(--text); }
.zoom:has(button) { border: 1px solid var(--control); }
.zoom button { min-height: 36px; }
</style>
