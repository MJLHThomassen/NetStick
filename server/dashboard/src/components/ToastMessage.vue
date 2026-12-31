<script setup lang="ts">
import { computed, shallowRef, watch } from "vue";
import { hideToast, openDialogs, toast } from "../store.ts";

// A dialog blocks everything outside it, so show the message inside the dialog.
const target = computed(() => openDialogs.value.at(-1) ?? "body");

// Keep the last message while it fades out.
const last = shallowRef(toast.value);
watch(toast, (now) => {
  if (now) last.value = now;
});

function undo() {
  const work = last.value?.undo;
  hideToast();
  work?.();
}
</script>

<template>
  <Teleport :to="target">
    <div id="toast" role="status" aria-live="polite" :class="{ shown: toast }">
      <span>{{ last?.text }}</span>
      <button v-if="last?.undo" type="button" @click="undo">Undo</button>
    </div>
  </Teleport>
</template>

<style>
#toast { position: fixed; z-index: 9; left: 50%; bottom: 24px; transform: translateX(-50%); display: flex; align-items: center; gap: var(--space-3); width: max-content; max-width: calc(100vw - 32px); padding: 6px 18px; min-height: 44px; background: var(--text); color: var(--page); overflow-wrap: anywhere; visibility: hidden; opacity: 0; transition: opacity .2s, visibility .2s; }
#toast.shown { visibility: visible; opacity: 1; }
#toast button { flex: none; min-height: 32px; margin-right: -10px; padding: 0 10px; border: 0; background: none; color: inherit; text-decoration: underline; text-underline-offset: 3px; }
</style>
