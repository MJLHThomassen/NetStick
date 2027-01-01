<script setup lang="ts">
// A button that copies a text, and says so for a moment.
import { ref } from "vue";
import { copyText } from "../lib/copy.ts";
import LineIcon from "./LineIcon.vue";

const props = defineProps<{
  text: string;
  /** For screen readers, for example "Copy the pairing code". */
  label: string;
}>();
const isCopied = ref(false);

async function copy(): Promise<void> {
  isCopied.value = await copyText(props.text);
  setTimeout(() => (isCopied.value = false), 2000);
}
</script>

<template>
  <button type="button" class="icon" :title="isCopied ? 'Copied' : label" :aria-label="isCopied ? 'Copied' : label" @click="copy">
    <LineIcon :name="isCopied ? 'save' : 'copy'" />
  </button>
</template>
