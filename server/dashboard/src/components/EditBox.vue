<script setup lang="ts">
// A text box that is shown in place of a text. Enter saves and Escape cancels.
import { onMounted, shallowRef, useTemplateRef } from "vue";
import IconButton from "./IconButton.vue";

defineOptions({ inheritAttrs: false });
const props = defineProps<{
  label: string;
  value: string;
  /** Number of characters to select. The default is all. */
  selected?: number;
}>();
const emit = defineEmits<{ save: [text: string]; cancel: [] }>();
const text = shallowRef(props.value);
const input = useTemplateRef("input");

onMounted(() => {
  input.value!.focus();
  input.value!.setSelectionRange(0, props.selected ?? props.value.length);
});

function submit() {
  const now = text.value.trim();
  if (now === props.value) emit("cancel");
  else emit("save", now);
}
</script>

<template>
  <!-- Prevent the default of Escape, or the dialog closes too. -->
  <form class="edit" @submit.prevent="submit" @keydown.esc.prevent="emit('cancel')">
    <input ref="input" v-model="text" :aria-label="label" autocomplete="off" v-bind="$attrs">
    <IconButton icon="save" label="Save" type="submit" />
    <IconButton icon="cancel" label="Cancel" @click="emit('cancel')" />
  </form>
</template>

<style>
form.edit { display: flex; align-items: center; min-width: 0; }
form.edit input { flex: 1; min-width: 0; padding: 6px 8px; border: 2px solid var(--accent); background: var(--surface); }
</style>
