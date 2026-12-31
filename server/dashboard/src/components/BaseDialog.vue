<script setup lang="ts">
import { nextTick, onBeforeUnmount, onMounted, useTemplateRef } from "vue";
import { openDialogs } from "../store.ts";

defineProps<{ label: string; large?: boolean }>();
const emit = defineEmits<{ close: [] }>();
const dialog = useTemplateRef("dialog");

onMounted(() => {
  dialog.value!.showModal();
  openDialogs.value = [...openDialogs.value, dialog.value!];
});
onBeforeUnmount(() => {
  openDialogs.value = openDialogs.value.filter((other) => other !== dialog.value);
});

/** The browser can close a dialog by itself. Open it again if it has to stay. */
async function closed() {
  emit("close");
  await nextTick();
  if (dialog.value && !dialog.value.open) dialog.value.showModal();
}

/** Close when clicking outside the dialog. Uses mousedown, because selecting text can end outside it. */
function closeOutside(event: MouseEvent) {
  const box = dialog.value!.getBoundingClientRect();
  const inside = event.clientX >= box.left && event.clientX <= box.right && event.clientY >= box.top && event.clientY <= box.bottom;
  if (!inside) emit("close");
}
</script>

<template>
  <Teleport to="body">
    <dialog ref="dialog" :class="{ large }" :aria-label="label" @cancel.self.prevent="emit('close')" @close="closed" @mousedown.self="closeOutside">
      <div class="stack"><slot /></div>
    </dialog>
  </Teleport>
</template>

<style>
dialog { overscroll-behavior: contain; width: min(560px, calc(100vw - 24px)); max-height: calc(100dvh - 24px); overflow: auto; padding: var(--space-5); border: 1px solid var(--border); background: var(--surface); color: var(--text); }
dialog.large { width: min(1240px, calc(100vw - 48px)); height: min(820px, calc(100dvh - 48px)); overflow: hidden; }
dialog.large > .stack { height: 100%; }

dialog::backdrop { overflow: hidden; overscroll-behavior: contain; background: rgb(0 0 0 / .5); }
</style>
