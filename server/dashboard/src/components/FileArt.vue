<script setup lang="ts">
// The small preview of a file. It is drawn when it scrolls into view, because drawing them all at once is slow.
import { computed, nextTick, onBeforeUnmount, onMounted, shallowRef, useTemplateRef, watch } from "vue";
import type { LibraryFile } from "../../../src/types.ts";
import { typeOf } from "../lib/file-types.ts";
import { canPreview, openPreview } from "../lib/previews.ts";
import SolidIcon from "./SolidIcon.vue";

const props = defineProps<{ file: LibraryFile }>();
const art = useTemplateRef("art");
const canvas = useTemplateRef("canvas");
const drawn = shallowRef(false);
const type = computed(() => typeOf(props.file.name));
const extension = computed(() => (props.file.name.includes(".") ? props.file.name.split(".").pop()!.toUpperCase().slice(0, 8) : "FILE"));

const observer = new IntersectionObserver((entries) => {
  if (!entries.some((entry) => entry.isIntersecting)) return;
  observer.disconnect();
  void draw();
}, { rootMargin: "200px" });
onMounted(() => canPreview(props.file) && observer.observe(art.value!));
onBeforeUnmount(() => observer.disconnect());
watch(() => `${props.file.sha256} ${extension.value}`, () => {
  drawn.value = false;
  void draw();
});

async function draw() {
  const { file } = props;
  const preview = canPreview(file) ? await openPreview(file) : null;
  if (!preview?.draw || file.sha256 !== props.file.sha256) return;
  drawn.value = true;
  await nextTick();
  if (canvas.value) preview.draw(canvas.value);
}
</script>

<template>
  <span ref="art" class="art" :class="{ drawn }" :style="{ background: drawn ? undefined : type.color }">
    <canvas v-if="drawn" ref="canvas" width="400" height="300"></canvas>
    <template v-else><SolidIcon :name="type.icon" :size="52" />{{ extension }}</template>
  </span>
</template>

<style>
.art { display: grid; place-content: center; justify-items: center; aspect-ratio: 4 / 3; width: 100%; color: var(--ink); font-weight: 600; font-size: 14px; line-height: 20px; }
.art.drawn { place-content: stretch; background: #fff; } /* previews need a light background */
.art canvas { width: 100%; height: 100%; }
</style>
