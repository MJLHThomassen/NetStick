<script setup lang="ts">
// A file on a stick that NetStick didn't put there.
import { computed, shallowRef, watch } from "vue";
import type { OwnFile } from "../../../src/types.ts";
import { formatBytes } from "../lib/format.ts";
import { useStickCopy } from "../lib/stick-copy.ts";
import ItemIcon from "./ItemIcon.vue";
import OwnFileDialog from "./OwnFileDialog.vue";

const props = defineProps<{
  file: OwnFile & { blocks: boolean };
  stickId: number;
  stickName: string;
  /** True if the stick can send this file now. */
  canOpen: boolean;
}>();
const file = useStickCopy(props.stickId, props.file.path);
const { copy, problem, saving, saved, conflict } = file;
const isOpen = shallowRef(false);
const folder = computed(() => props.file.path.slice(0, -file.name.length - 1).replaceAll("/", " / "));
const percent = computed(() => (copy.value?.size ? Math.floor((copy.value.bytesDone / copy.value.size) * 100) : 0));
// The dialog has a button to replace the other file.
watch(conflict, (message) => {
  if (message) isOpen.value = true;
});
</script>

<template>
  <div class="line own">
    <component
      :is="canOpen ? 'button' : 'div'" :type="canOpen ? 'button' : undefined" class="open"
      :title="canOpen ? `Open ${props.file.path}` : props.file.path" @click="canOpen && (isOpen = true)"
    >
      <ItemIcon :file="file.name" />
      <span class="label">
        <span class="name">{{ file.name }}</span>
        <span v-if="folder" class="name small muted">{{ folder }}</span>
        <span v-if="props.file.blocks && !saved" class="small error">The library has a different file with this name. Put this one on the server to replace it, or delete it on the stick.</span>
        <span v-if="problem && !isOpen" class="small error" role="alert">{{ problem }}</span>
      </span>
      <span class="small muted info">{{ formatBytes(props.file.size) }}</span>
    </component>
    <span v-if="saved" class="put done small good">On the server now</span>
    <button v-else-if="canOpen" type="button" class="put" :disabled="saving" :aria-label="`Put ${file.name} on the server`" @click="file.save()">
      {{ saving ? `Copying ${percent}%` : "Put on the server" }}
    </button>
    <OwnFileDialog v-if="isOpen" :file="file" :size="props.file.size" :stick-name="stickName" @close="isOpen = false" />
  </div>
</template>

<style>
.own { gap: var(--space-3); padding: 0 14px 0 0; }
.own .open { display: flex; flex: 1; align-items: center; gap: var(--space-3); min-width: 0; padding: 8px 0 8px 14px; border: 0; background: none; font-weight: 400; text-align: left; justify-content: flex-start; }
.own .open:is(button):hover { background: var(--soft); }
.own .put.done { border: 0; background: none; text-align: center; line-height: 36px; }
.own button.put:enabled:hover { background: var(--soft); }
.own .label { display: grid; flex: 1; min-width: 0; }
.own .put { border: 1px solid var(--control); background: var(--surface); flex: none; min-width: 152px; min-height: 36px; font-size: 14px; }

@media (max-width: 560px) {
  .own { flex-wrap: wrap; gap: 0; padding: 0; }
  .own .open { flex-basis: 100%; padding-right: 14px; }
  .own .put { margin: 0 14px 10px 46px; }
}
</style>
