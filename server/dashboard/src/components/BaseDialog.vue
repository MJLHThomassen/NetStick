<script setup lang="ts">
import { onBeforeUnmount, onMounted, useTemplateRef } from "vue";
import { openDialogs } from "../store.ts";

defineProps<{ label: string; wide?: boolean }>();
const emit = defineEmits<{ close: [] }>();
const dialog = useTemplateRef("dialog");

onMounted(() => {
  dialog.value!.showModal();
  openDialogs.value = [...openDialogs.value, dialog.value!];
});
onBeforeUnmount(() => {
  openDialogs.value = openDialogs.value.filter((other) => other !== dialog.value);
});

/** Close when clicking outside the dialog. Uses mousedown, because selecting text can end outside it. */
function closeOutside(event: MouseEvent) {
  const box = dialog.value!.getBoundingClientRect();
  const inside = event.clientX >= box.left && event.clientX <= box.right && event.clientY >= box.top && event.clientY <= box.bottom;
  if (!inside) emit("close");
}
</script>

<template>
  <Teleport to="body">
    <dialog ref="dialog" :class="{ wide }" :aria-label="label" @cancel.self.prevent="emit('close')" @close="emit('close')" @mousedown.self="closeOutside">
      <div class="stack"><slot /></div>
    </dialog>
  </Teleport>
</template>

<style>
dialog { width: min(560px, calc(100vw - 24px)); max-height: calc(100dvh - 24px); overflow: auto; padding: var(--space-5); border: 1px solid var(--border); background: var(--surface); color: var(--text); }
dialog.wide { width: min(760px, calc(100vw - 24px)); }
dialog::backdrop { background: rgb(0 0 0 / .5); }
</style>
