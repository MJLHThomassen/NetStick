<script setup lang="ts">
// The files on a stick that NetStick didn't put there.
import { computed, shallowRef, watch } from "vue";
import type { OwnFile, Stick } from "../../../src/types.ts";
import { count, formatBytes, messageOf } from "../lib/format.ts";
import { api } from "../store.ts";
import ItemIcon from "./ItemIcon.vue";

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
const found = computed(() => (own.value?.files ?? [])
  .filter((file) => file.path.toLowerCase().includes(find.value))
  .sort((a, b) => Number(b.blocks) - Number(a.blocks)));
const shown = computed(() => found.value.slice(0, MAX_SHOWN).map((file) => {
  const slash = file.path.lastIndexOf("/");
  return { ...file, name: file.path.slice(slash + 1), folder: file.path.slice(0, Math.max(0, slash)).replaceAll("/", " / ") };
}));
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
      <p class="small muted">NetStick didn't put these here. It won't change or delete them.</p>
    </div>
    <p v-if="problem" class="error">{{ problem }}</p>
    <p v-else-if="!stick.ownFiles" class="small muted">This stick hasn't sent a list of its files yet. It may need newer firmware.</p>
    <div v-else-if="own" class="tree">
      <div v-for="file in shown" :key="file.path" class="line own">
        <ItemIcon :file="file.name" />
        <div class="label">
          <span class="name" :title="file.path">{{ file.name }}</span>
          <span v-if="file.folder" class="name small muted">{{ file.folder }}</span>
          <div v-if="file.blocks" class="small error">The library has a different file with this name. Delete or rename one of them.</div>
        </div>
        <span class="small muted info">{{ formatBytes(file.size) }}</span>
      </div>
      <p v-if="!shown.length" class="nothing muted">{{ own.count ? "Nothing found." : "There are no other files on this stick." }}</p>
    </div>
    <p v-if="hidden > 0" class="small muted">And {{ count(hidden, "more file") }}.</p>
  </section>
</template>

<style>
.own { gap: var(--space-3); padding: 8px 14px; }
.own .label { flex: 1; min-width: 0; }
</style>
