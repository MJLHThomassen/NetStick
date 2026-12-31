<script setup lang="ts">
// Shows a file that is only on a stick.
import { computed, onMounted, shallowRef } from "vue";
import { formatBytes } from "../lib/format.ts";
import type { OwnFileCopy } from "../lib/stick-copy.ts";
import FilePreview from "./FilePreview.vue";
import FileView from "./FileView.vue";
import LineIcon from "./LineIcon.vue";
import NoticeBox from "./NoticeBox.vue";
import ProgressBar from "./ProgressBar.vue";

const props = defineProps<{ file: OwnFileCopy; size: number; stickName: string }>();
const emit = defineEmits<{ close: [] }>();
const { copy, source, problem, saving, saved, conflict } = props.file;
const previewFacts = shallowRef<[label: string, value: string][]>([]);
const facts = computed<[label: string, value: string][]>(() => [["File size", formatBytes(props.size)], ["Place on the stick", props.file.path], ...previewFacts.value]);
onMounted(() => {
  if (!problem.value) void props.file.load();
});

async function save(replace: boolean) {
  if (await props.file.save(replace)) emit("close");
}
</script>

<template>
  <FileView :label="file.name" :facts="facts" @close="emit('close')">
    <template #title>
      <div>
        <h2>{{ file.name }}</h2>
        <p class="small muted">Only on {{ stickName }}</p>
      </div>
    </template>
    <template #preview>
      <div v-if="problem" class="stack">
        <NoticeBox type="bad">{{ problem }}</NoticeBox>
        <div><button type="button" @click="file.load()">Try again</button></div>
      </div>
      <FilePreview v-else-if="source" :source="source" @facts="previewFacts = $event" />
      <div v-else class="loading" role="status">
        <p>Getting the file from the stick</p>
        <ProgressBar label="Copied from the stick" :part="copy?.size ? copy.bytesDone / copy.size : 0" />
        <p class="small muted">{{ formatBytes(copy?.bytesDone ?? 0) }} of {{ formatBytes(size) }}</p>
      </div>
    </template>
    <NoticeBox v-if="conflict" type="warn">
      <p>{{ conflict }}</p>
      <button type="button" class="replace" :disabled="saving" @click="save(true)">Replace the file on the server</button>
    </NoticeBox>
    <template #actions>
      <button type="button" class="primary" :disabled="saving || saved || !source || !!conflict" @click="save(false)">Put on the server</button>
      <a v-if="source" class="button" :href="source.url"><LineIcon name="download" />Download</a>
    </template>
  </FileView>
</template>

<style>
.loading { display: grid; gap: var(--space-2); padding: var(--space-5) var(--space-4); background: var(--soft); }
.notice .replace { margin-top: var(--space-2); }
</style>
