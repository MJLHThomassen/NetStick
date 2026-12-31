<script setup lang="ts">
import { computed, onMounted, shallowRef, useTemplateRef } from "vue";
import type { LibraryFile } from "../../../src/types.ts";
import { formatBytes } from "../lib/format.ts";
import { canPreview, openPreview, type Preview } from "../lib/previews.ts";
import BaseDialog from "./BaseDialog.vue";
import ItemTitle from "./ItemTitle.vue";
import StickChecks from "./StickChecks.vue";

const props = defineProps<{ file: LibraryFile }>();
const emit = defineEmits<{ close: [] }>();
const canvas = useTemplateRef("canvas");
const preview = shallowRef<Preview | null>(null);
const facts = computed(() => [
  ["File size", formatBytes(props.file.size)],
  ["Added", new Date(props.file.updatedAt).toLocaleDateString()],
  ...(preview.value?.facts ?? []),
]);

onMounted(async () => {
  if (canPreview(props.file)) preview.value = await openPreview(props.file);
});
/** Draw the preview as soon as the canvas is on the page. */
const draw = () => preview.value?.draw?.(canvas.value!);
</script>

<template>
  <BaseDialog :label="file.name" @close="emit('close')">
    <ItemTitle kind="file" :item="file" />
    <div v-if="preview?.draw" class="preview drawn">
      <canvas ref="canvas" width="1000" height="750" role="img" :aria-label="`Preview of ${file.name}`" @vue:mounted="draw"></canvas>
    </div>
    <div v-else-if="preview?.text" class="preview"><pre tabindex="0">{{ preview.text }}</pre></div>
    <dl>
      <div v-for="[label, value] in facts" :key="label"><dt>{{ label }}</dt><dd>{{ value }}</dd></div>
    </dl>
    <div v-if="preview?.colors" class="threads" role="img" aria-label="Thread colours in sewing order">
      <i v-for="(color, index) in preview.colors" :key="index" :style="{ background: color }"></i>
    </div>
    <StickChecks :file="file" />
    <section class="part">
      <div class="row">
        <a class="button" :href="`/api/files/${file.id}/content`">Download</a>
        <span class="spacer"></span>
        <button type="button" @click="emit('close')">Close</button>
      </div>
    </section>
  </BaseDialog>
</template>

<style>
.preview { background: var(--soft); }
.preview.drawn { border: 1px solid var(--border); background: #fff; } /* previews need a light background */
.preview canvas { display: block; width: 100%; aspect-ratio: 4 / 3; }
pre { margin: 0; padding: 12px; max-height: 260px; overflow: auto; font: 14px/20px var(--font-code); white-space: pre-wrap; overflow-wrap: anywhere; }
.threads { display: flex; flex-wrap: wrap; gap: 4px; }
.threads i { width: 24px; height: 24px; border: 1px solid var(--control); }
</style>
