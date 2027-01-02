<script setup lang="ts">
// The viewer for embroidery designs. It is the same one as on the page of the stick.
import { onMounted, useTemplateRef } from "vue";
import type { Design } from "../../../../firmware/components/web_page/page/designs.js";
import { makeStitchViewer } from "../../../../firmware/components/web_page/page/stitches.js";

const props = defineProps<{ design: Design; label: string }>();
const box = useTemplateRef("box");
onMounted(() => box.value!.replaceWith(makeStitchViewer(props.design, props.label)));
</script>

<template>
  <div ref="box"></div>
</template>

<style>
@import "../../../../firmware/components/web_page/page/stitches.css";
</style>
