<script setup lang="ts">
import { computed } from "vue";
import type { Stick } from "../../../src/types.ts";
import { ago, count, formatBytes } from "../lib/format.ts";
import { act, api, tree, updateStick } from "../store.ts";
import EditableText from "./EditableText.vue";
import IconButton from "./IconButton.vue";
import MirrorSwitch from "./MirrorSwitch.vue";
import PairingCode from "./PairingCode.vue";
import StickStatus from "./StickStatus.vue";
import StickWarnings from "./StickWarnings.vue";

const props = defineProps<{ stick: Stick }>();

const facts = computed(() => {
  const { board, firmware, lastSeenAt, syncedAt } = props.stick;
  return [
    ["Board", board],
    ["Firmware", firmware],
    ["Last seen", lastSeenAt && ago(lastSeenAt)],
    ["Last synced", syncedAt && ago(syncedAt)],
  ].filter(([, value]) => value);
});

/** Describe what is on the stick, for example "Christmas, Flowers and 3 more". */
const contents = computed(() => {
  const { stick } = props;
  const list = stick.mirror ? stick.leftOut : stick;
  const names = [
    ...(list.root ? ["Root"] : []),
    ...tree.value.folders.filter((folder) => list.folderIds.includes(folder.id)).map((folder) => folder.name),
    ...tree.value.files.filter((file) => list.fileIds.includes(file.id)).map((file) => file.name),
  ];
  const text = names.length > 3 ? `${names.slice(0, 2).join(", ")} and ${names.length - 2} more` : names.join(", ");
  if (stick.mirror) return text ? `Everything except ${text}` : "Everything on the server";
  return text || "Nothing chosen yet";
});

function remove() {
  const { id, name } = props.stick;
  void act(() => api("DELETE", `/api/sticks/${id}`), `${name} removed`, () => api("POST", `/api/sticks/${id}/restore`));
}
</script>

<template>
  <article class="card stack">
    <div class="stick-title">
      <span class="dot" :class="{ on: stick.online }" role="img" :aria-label="stick.online ? 'Online' : 'Offline'"></span>
      <EditableText
        :action="`Rename ${stick.name}`" label="New name" :value="stick.name" required maxlength="60"
        :save="(name) => updateStick(stick, { name }, `Renamed to ${name}`)"
      >
        <h3>{{ stick.name }}</h3>
        <template #tools><IconButton icon="delete" :label="`Remove ${stick.name}`" @click="remove" /></template>
      </EditableText>
    </div>
    <StickStatus :stick="stick" />
    <PairingCode v-if="!stick.paired" :stick="stick" />
    <div v-if="stick.totalBytes !== null && stick.freeBytes !== null">
      <meter min="0" :max="stick.totalBytes" :value="stick.totalBytes - stick.freeBytes" aria-label="Space used"></meter>
      <p class="small muted">{{ formatBytes(stick.freeBytes) }} free of {{ formatBytes(stick.totalBytes) }}</p>
    </div>
    <section class="part">
      <div class="contents">
        <div>
          <div>{{ count(stick.fileCount, "file") }}, {{ formatBytes(stick.fileBytes) }}</div>
          <div class="small muted name" :title="contents">{{ contents }}</div>
        </div>
        <a class="button" :href="`#sticks/${stick.id}`" :aria-label="`Choose files for ${stick.name}`">Choose files</a>
      </div>
      <div class="contents"><span>Mirror the whole server</span><MirrorSwitch :stick="stick" /></div>
      <p v-if="stick.ownFiles?.count" class="small muted">{{ count(stick.ownFiles.count, "other file") }} on the stick</p>
      <StickWarnings :stick="stick" />
    </section>
    <section v-if="facts.length" class="part">
      <dl class="facts">
        <div v-for="[label, value] in facts" :key="label!"><dt>{{ label }}</dt><dd>{{ value }}</dd></div>
      </dl>
    </section>
    <section class="part">
      <div class="base">
        <div class="small muted">Folder on the stick</div>
        <EditableText
          :action="`Change the folder on ${stick.name}`" label="Folder on the stick" :value="stick.basePath" placeholder="Top of the drive"
          :save="(basePath) => updateStick(stick, { basePath }, 'Folder on the stick changed')"
        >
          <span>{{ stick.basePath || "Top of the drive" }}</span>
        </EditableText>
        <p class="small muted hint">Only needed if your machine reads files from a fixed folder, like EMB/Embf on some Janome machines.</p>
      </div>
      <PairingCode v-if="stick.paired" :stick="stick" />
    </section>
  </article>
</template>

<style>
.dot { width: 10px; height: 10px; border-radius: 50%; background: var(--muted); flex: none; }
.dot.on { background: var(--good); }
meter { width: 100%; height: 12px; }
.stick-title { display: flex; align-items: center; gap: 10px; }
.stick-title > :last-child { flex: 1; }
.stick-title h3 { font-size: 18px; margin-right: 6px; }
.base .hint { display: none; margin-top: 4px; }
.base:has(form) .hint { display: block; }
.contents { display: flex; align-items: center; gap: 10px; }
.contents > :first-child { flex: 1; min-width: 0; }
.contents .button { flex: none; }
.facts { grid-template-columns: repeat(2, minmax(0, 1fr)); }
.facts dd { overflow-wrap: anywhere; }
.facts dd::first-letter { text-transform: uppercase; }
</style>
