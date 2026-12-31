<script setup lang="ts">
// Shows a file as a page of its own, for a phone. The rest of the dashboard is hidden.
import { onBeforeUnmount, onMounted, useTemplateRef } from "vue";
import { showsFilePage } from "../store.ts";
import LineIcon from "./LineIcon.vue";

defineProps<{ label: string }>();
const emit = defineEmits<{ close: [] }>();
const back = useTemplateRef("back");
const oldScroll = scrollY;
const oldFocus = document.activeElement;

onMounted(() => {
  showsFilePage.value = true;
  scrollTo(0, 0);
  back.value!.focus({ preventScroll: true });
});
onBeforeUnmount(() => {
  showsFilePage.value = false;
  // Wait until the rest of the dashboard is back.
  requestAnimationFrame(() => {
    if (oldFocus instanceof HTMLElement) oldFocus.focus({ preventScroll: true });
    scrollTo(0, oldScroll);
  });
});
</script>

<template>
  <Teleport to="#file-page">
    <section class="stack" :aria-label="label">
      <div><button ref="back" type="button" class="quiet back" @click="emit('close')"><LineIcon name="back" />Back</button></div>
      <slot />
    </section>
  </Teleport>
</template>

<style>
button.back { margin-left: -12px; padding: 6px 12px; color: var(--accent); }
</style>
