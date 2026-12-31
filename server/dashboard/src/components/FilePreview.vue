<script setup lang="ts">
// The large preview of a file.
import { onMounted, shallowRef, useTemplateRef, watch } from "vue";
import { mediaOf } from "../../../src/media-types.ts";
import { canDraw, openPreview, openText, type Preview, type Source, viewUrl } from "../lib/previews.ts";
import StitchCanvas from "./StitchCanvas.vue";
import StitchPlayer from "./StitchPlayer.vue";

const props = defineProps<{ source: Source }>();
const emit = defineEmits<{
  facts: [facts: [label: string, value: string][]];
  /** Is sent if this is a text file. */
  text: [];
}>();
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
    if (drawing.value) {
      sewn.value = drawing.value.stitches ?? 0;
      return emit("facts", drawing.value.facts ?? []);
    }
    text.value = await openText(props.source);
    if (text.value) emit("text");
    else problem.value = "There is no preview for this type of file.";
  } catch {
    problem.value = "Can't load the preview.";
  }
});
/** Number of stitches to show. */
const sewn = shallowRef(0);
watch(canvas, () => canvas.value && drawing.value!.draw(canvas.value), { flush: "post" });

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
  <iframe v-else-if="kind === 'page'" class="preview light" sandbox="" :src="url" :title="`Preview of ${source.name}`"></iframe>
  <StitchCanvas v-else-if="drawing?.stitches" :drawing="drawing" :sewn="sewn" :label="`Preview of ${source.name}`" />
  <div v-else-if="drawing" class="preview light">
    <canvas ref="canvas" width="1000" height="750" role="img" :aria-label="`Preview of ${source.name}`"></canvas>
  </div>
  <p v-else-if="text && !text.text" class="preview none muted">This file is empty.</p>
  <div v-else-if="text" class="preview text">
    <pre tabindex="0" :aria-label="`Text of ${source.name}`">{{ text.text }}</pre>
    <p v-if="text.more" class="small muted more">This is only the start of the file. Download it to see the rest.</p>
  </div>
  <StitchPlayer v-if="drawing?.stitches" v-model="sewn" :stitches="drawing.stitches" />
  <div v-if="drawing?.colors" class="threads" role="img" aria-label="Thread colours in sewing order">
    <i v-for="(color, index) in drawing.colors" :key="index" :style="{ background: color }"></i>
  </div>
</template>

<style>
.preview { position: relative; width: 100%; background: var(--soft); }
.preview.light { border: 1px solid var(--border); background: #fff; } /* previews need a light background */
.preview.none { padding: var(--space-5) var(--space-4); text-align: center; }
.preview img, .preview canvas { display: block; max-width: 100%; margin: 0 auto; object-fit: contain; }
.preview img { min-height: 40px; }
video.preview { background: #000; }
audio.preview { background: none; }
iframe.preview { border: 1px solid var(--border); }
pre { margin: 0; padding: 12px; overflow: auto; font: 14px/20px var(--font-code); white-space: pre-wrap; overflow-wrap: anywhere; }
.preview .more { padding: var(--space-2) 12px; border-top: 1px solid var(--border); }
.threads { display: flex; flex-wrap: wrap; gap: 4px; }
.threads i { width: 24px; height: 24px; border: 1px solid var(--control); }

/* In a window the preview takes all the space. */
.file-view:not(.on-page) .preview:not(.none, audio) { flex: 1; min-height: 0; }
.file-view:not(.on-page) .preview :is(img, canvas) { width: 100%; height: 100%; }
.file-view:not(.on-page) .preview img { object-fit: scale-down; }
.preview.text { display: flex; flex-direction: column; }
.preview.text pre { flex: 1; min-height: 0; }

.on-page .preview :is(img, canvas), .on-page video.preview, .on-page .preview pre { max-height: 60dvh; }
.on-page iframe.preview { height: 60dvh; }
</style>
