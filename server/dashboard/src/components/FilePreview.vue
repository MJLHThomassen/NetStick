<script setup lang="ts">
// The large preview of a file.
import { onMounted, shallowRef, useTemplateRef } from "vue";
import { mediaOf } from "../../../src/media-types.ts";
import { canDraw, openPreview, openText, type Preview, type Source, viewUrl } from "../lib/previews.ts";

const props = defineProps<{ source: Source }>();
const emit = defineEmits<{ facts: [facts: [label: string, value: string][]] }>();
const kind = props.source.size ? mediaOf(props.source.name)?.kind : undefined;
const url = viewUrl(props.source);
const canShowPdf = navigator.pdfViewerEnabled;

const canvas = useTemplateRef("canvas");
const drawing = shallowRef<Preview | null>(null);
const text = shallowRef<{ text: string; more: boolean } | null>(null);
const problem = shallowRef("");
const fail = () => (problem.value = "Your browser can't show this file.");

onMounted(async () => {
  if (kind) return;
  try {
    if (canDraw(props.source)) drawing.value = await openPreview(props.source);
    if (drawing.value) return emit("facts", drawing.value.facts ?? []);
    text.value = await openText(props.source);
    if (!text.value) problem.value = props.source.size ? "There is no preview for this type of file." : "This file is empty.";
  } catch {
    problem.value = "Can't load the preview.";
  }
});
/** Draw the preview as soon as the canvas is on the page. */
const draw = () => drawing.value?.draw(canvas.value!);

function showSize(event: Event) {
  const { naturalWidth, naturalHeight } = event.target as HTMLImageElement;
  if (naturalWidth) emit("facts", [["Picture size", `${naturalWidth} × ${naturalHeight} pixels`]]);
}
</script>

<template>
  <p v-if="problem" class="preview none muted">{{ problem }}</p>
  <div v-else-if="kind === 'image'" class="preview light"><img :src="url" :alt="`Preview of ${source.name}`" @load="showSize" @error="fail"></div>
  <video v-else-if="kind === 'video'" class="preview" controls playsinline preload="metadata" :src="url" :aria-label="source.name" @error="fail"></video>
  <audio v-else-if="kind === 'audio'" class="preview" controls preload="metadata" :src="url" :aria-label="source.name" @error="fail"></audio>
  <template v-else-if="kind === 'pdf'">
    <iframe v-if="canShowPdf" class="preview" :src="url" :title="`Preview of ${source.name}`"></iframe>
    <div><a class="button" :href="url" target="_blank">Open in a new tab</a></div>
  </template>
  <div v-else-if="drawing" class="preview light">
    <canvas ref="canvas" width="1000" height="750" role="img" :aria-label="`Preview of ${source.name}`" @vue:mounted="draw"></canvas>
  </div>
  <div v-else-if="text" class="preview">
    <pre tabindex="0" :aria-label="`Text of ${source.name}`">{{ text.text }}</pre>
    <p v-if="text.more" class="small muted more">This is only the start of the file. Download it to see the rest.</p>
  </div>
  <div v-if="drawing?.colors" class="threads" role="img" aria-label="Thread colours in sewing order">
    <i v-for="(color, index) in drawing.colors" :key="index" :style="{ background: color }"></i>
  </div>
</template>

<style>
.preview { width: 100%; background: var(--soft); }
.preview.light { border: 1px solid var(--border); background: #fff; } /* previews need a light background */
.preview.none { padding: var(--space-5) var(--space-4); text-align: center; }
.preview img { display: block; max-width: 100%; max-height: 56vh; min-height: 40px; margin: 0 auto; object-fit: contain; }
.preview canvas { display: block; max-width: 100%; max-height: 56vh; margin: 0 auto; aspect-ratio: 4 / 3; }
video.preview { max-height: 56vh; background: #000; }
audio.preview { background: none; }
iframe.preview { height: 60vh; border: 1px solid var(--border); }
pre { margin: 0; padding: 12px; max-height: 50vh; overflow: auto; font: 14px/20px var(--font-code); white-space: pre-wrap; overflow-wrap: anywhere; }
.preview .more { padding: var(--space-2) 12px; border-top: 1px solid var(--border); }
.threads { display: flex; flex-wrap: wrap; gap: 4px; }
.threads i { width: 24px; height: 24px; border: 1px solid var(--control); }
</style>
