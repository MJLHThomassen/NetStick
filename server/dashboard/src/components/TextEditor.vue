<script setup lang="ts">
// Edit a text file from the library.
import { onBeforeUnmount, onMounted, shallowRef, useTemplateRef } from "vue";
import type { LibraryFile } from "../../../src/types.ts";
import { createEditor, type EditorView } from "../lib/editor.ts";
import { messageOf } from "../lib/format.ts";
import { sourceOf } from "../lib/previews.ts";
import { readText, type TextFormat, writeText } from "../lib/text-files.ts";
import { changeContents } from "../store.ts";
import NoticeBox from "./NoticeBox.vue";

const props = defineProps<{
  file: LibraryFile;
  /** True to tell the user to save first. */
  warn: boolean;
}>();
const emit = defineEmits<{ close: [] }>();
/** True if there are changes that aren't saved. */
const isChanged = defineModel<boolean>("changed", { required: true });

const box = useTemplateRef("box");
const editor = shallowRef<EditorView | null>(null);
const problem = shallowRef("");
const saving = shallowRef(false);
let oldBytes = new Uint8Array();
let format: TextFormat;

onMounted(async () => {
  try {
    const response = await fetch(sourceOf(props.file).url);
    if (!response.ok) throw new Error();
    oldBytes = new Uint8Array(await response.arrayBuffer());
    const found = readText(oldBytes, false);
    if (!found) throw new Error();
    format = found.format;
    // The user can close the file while it is loading.
    if (box.value) editor.value = createEditor(box.value, found.text, `Text of ${props.file.name}`, (now) => (isChanged.value = now));
  } catch {
    problem.value = "Can't open this file to edit it.";
  }
});

/** Ask before the browser tab closes. */
function warnUnload(event: BeforeUnloadEvent) {
  if (isChanged.value) event.preventDefault();
}
addEventListener("beforeunload", warnUnload);
onBeforeUnmount(() => {
  removeEventListener("beforeunload", warnUnload);
  isChanged.value = false;
  editor.value?.destroy();
});

async function save() {
  if (saving.value || !editor.value) return;
  if (!isChanged.value) return emit("close");
  saving.value = true;
  problem.value = "";
  try {
    await changeContents(props.file, oldBytes, writeText(editor.value.state.doc.toString(), format));
    emit("close");
  } catch (error) {
    problem.value = messageOf(error);
  } finally {
    saving.value = false;
  }
}
</script>

<template>
  <form class="editor" @submit.prevent="save" @keydown.ctrl.s.prevent="save" @keydown.meta.s.prevent="save">
    <div ref="box" class="box"></div>
    <NoticeBox v-if="problem" type="bad">{{ problem }}</NoticeBox>
    <NoticeBox v-else-if="warn && isChanged" type="warn">Your changes aren't saved yet. Click Save, or Cancel to lose them.</NoticeBox>
    <div class="row">
      <button type="submit" class="primary" :disabled="saving || !editor">Save</button>
      <button type="button" @click="emit('close')">Cancel</button>
    </div>
  </form>
</template>

<style>
.editor { display: flex; flex: 1; flex-direction: column; gap: var(--space-3); min-height: 0; }
.editor .box { flex: 1; min-height: 0; border: 1px solid var(--control); }
.on-page .editor .box { flex: none; height: 55dvh; }
</style>
