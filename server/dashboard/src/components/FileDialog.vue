<script setup lang="ts">
// Shows a file from the library.
import { computed, defineAsyncComponent, shallowRef, watch } from "vue";
import { mediaOf } from "../../../src/media-types.ts";
import type { LibraryFile } from "../../../src/types.ts";
import { formatBytes } from "../lib/format.ts";
import { sourceOf } from "../lib/previews.ts";
import FilePreview from "./FilePreview.vue";
import FileView from "./FileView.vue";
import ItemTitle from "./ItemTitle.vue";
import LineIcon from "./LineIcon.vue";
import StickChecks from "./StickChecks.vue";

// The editor is large, so only load it when it is needed.
const TextEditor = defineAsyncComponent(() => import("./TextEditor.vue"));

const props = defineProps<{ file: LibraryFile }>();
const emit = defineEmits<{ close: [] }>();
const MAX_EDIT_BYTES = 1024 * 1024;

const source = computed(() => sourceOf(props.file));
const previewKey = computed(() => `${props.file.sha256} ${props.file.name}`);
const previewFacts = shallowRef<[label: string, value: string][]>([]);
const isText = shallowRef(false);
watch(previewKey, () => {
  previewFacts.value = [];
  isText.value = false;
});
const facts = computed<[label: string, value: string][]>(() => [
  ["File size", formatBytes(props.file.size)],
  ["Added", new Date(props.file.updatedAt).toLocaleDateString()],
  ...previewFacts.value,
]);

const isEditing = shallowRef(false);
const isChanged = shallowRef(false);
const warn = shallowRef(false);
const canEdit = computed(() => (isText.value || mediaOf(props.file.name)?.kind === "page") && props.file.size <= MAX_EDIT_BYTES);

function edit() {
  warn.value = false;
  isEditing.value = true;
}
</script>

<template>
  <FileView :label="file.name" :facts="facts" :locked="isChanged" @close="emit('close')" @blocked="warn = true">
    <template #title><ItemTitle kind="file" :item="file" /></template>
    <template #preview>
      <TextEditor v-if="isEditing" v-model:changed="isChanged" :file="file" :warn="warn" @close="isEditing = false" />
      <FilePreview v-else :key="previewKey" :source="source" @facts="previewFacts = $event" @text="isText = true" />
    </template>
    <StickChecks :file="file" />
    <template #actions>
      <button v-if="canEdit && !isEditing" type="button" @click="edit"><LineIcon name="rename" />Edit</button>
      <a class="button" :href="source.url"><LineIcon name="download" />Download</a>
    </template>
  </FileView>
</template>
