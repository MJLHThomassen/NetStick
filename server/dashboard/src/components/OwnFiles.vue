<script setup lang="ts">
// The files on a stick that NetStick didn't put there.
import { computed, shallowRef, watch } from "vue";
import type { OwnFile, Stick } from "../../../src/types.ts";
import { count, messageOf } from "../lib/format.ts";
import { sortOwnFiles } from "../lib/sort.ts";
import { api } from "../store.ts";
import OwnFileRow from "./OwnFileRow.vue";

const props = defineProps<{ stick: Stick; find: string }>();
const MAX_SHOWN = 200;
/** `blocks` is true if a chosen file has the same name. */
const own = shallowRef<{ files: (OwnFile & { blocks: boolean })[]; count: number } | null>(null);
const problem = shallowRef("");

async function load() {
  if (!props.stick.ownFiles) return;
  try {
    own.value = await api("GET", `/api/sticks/${props.stick.id}/own-files`);
    problem.value = "";
  } catch (error) {
    problem.value = messageOf(error);
  }
}
// Load the list again if the stick sent a new one, or if other files were chosen.
watch(() => `${props.stick.ownFiles?.at} ${props.stick.fileCount} ${props.stick.fileBytes} ${props.stick.basePath}`, load, { immediate: true });

const find = computed(() => props.find.trim().toLowerCase());
const found = computed(() => sortOwnFiles((own.value?.files ?? []).filter((file) => file.path.toLowerCase().includes(find.value)))
  .sort((a, b) => Number(b.blocks) - Number(a.blocks)));
const shown = computed(() => found.value.slice(0, MAX_SHOWN));
const canOpen = computed(() => props.stick.online && props.stick.device !== null);
/** The number of files that are not in the list. */
const hidden = computed(() => {
  const notSent = own.value && !find.value ? own.value.count - own.value.files.length : 0;
  return found.value.length - shown.value.length + notSent;
});
</script>

<template>
  <section id="own-files" class="stack">
    <div>
      <h2>Other files on the stick</h2>
      <p class="small muted">
        NetStick didn't put these here. It won't change or delete them.
        <template v-if="stick.ownFiles?.count && !stick.device">You can open them when the stick is connected.</template>
        <template v-else-if="stick.ownFiles?.count && !stick.online">Turn the stick on to open them or put them on the server.</template>
      </p>
    </div>
    <p v-if="problem" class="error">{{ problem }}</p>
    <p v-else-if="!stick.ownFiles" class="small muted">This stick hasn't sent a list of its files yet.</p>
    <div v-else-if="own" class="tree">
      <OwnFileRow
        v-for="file in shown" :key="`${file.path} ${file.size}`" :file="file" :stick-id="stick.id" :stick-name="stick.name" :can-open="canOpen"
      />
      <p v-if="!shown.length" class="nothing muted">{{ own.count ? "Nothing found." : "There are no other files on this stick." }}</p>
    </div>
    <p v-if="hidden > 0" class="small muted">And {{ count(hidden, "more file") }}.</p>
  </section>
</template>
