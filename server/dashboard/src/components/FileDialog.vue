<script setup lang="ts">
import { computed, shallowRef } from "vue";
import type { LibraryFile } from "../../../src/types.ts";
import { formatBytes } from "../lib/format.ts";
import { sourceOf } from "../lib/previews.ts";
import BaseDialog from "./BaseDialog.vue";
import FilePreview from "./FilePreview.vue";
import ItemTitle from "./ItemTitle.vue";
import StickChecks from "./StickChecks.vue";

const props = defineProps<{ file: LibraryFile }>();
const emit = defineEmits<{ close: [] }>();
const source = computed(() => sourceOf(props.file));
const previewFacts = shallowRef<[label: string, value: string][]>([]);
const facts = computed(() => [
  ["File size", formatBytes(props.file.size)],
  ["Added", new Date(props.file.updatedAt).toLocaleDateString()],
  ...previewFacts.value,
]);
</script>

<template>
  <BaseDialog :label="file.name" wide @close="emit('close')">
    <ItemTitle kind="file" :item="file" />
    <FilePreview :key="`${file.sha256} ${file.name}`" :source="source" @facts="previewFacts = $event" />
    <dl>
      <div v-for="[label, value] in facts" :key="label"><dt>{{ label }}</dt><dd>{{ value }}</dd></div>
    </dl>
    <StickChecks :file="file" />
    <section class="part">
      <div class="row">
        <a class="button" :href="source.url">Download</a>
        <span class="spacer"></span>
        <button type="button" @click="emit('close')">Close</button>
      </div>
    </section>
  </BaseDialog>
</template>
