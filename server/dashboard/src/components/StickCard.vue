<script setup lang="ts">
import { computed, shallowRef } from "vue";
import type { Stick } from "../../../src/types.ts";
import { ago, count, formatBytes } from "../lib/format.ts";
import { addressOf, isMock, stateOf } from "../lib/stick-state.ts";
import { isNarrow } from "../lib/narrow.ts";
import { act, api, newPairCode, openStick, pairCodes, tree, updateStick } from "../store.ts";
import EditableText from "./EditableText.vue";
import IconButton from "./IconButton.vue";
import LineIcon from "./LineIcon.vue";
import MirrorSwitch from "./MirrorSwitch.vue";
import MockStick from "./MockStick.vue";
import PairingCode from "./PairingCode.vue";
import ProgressBar from "./ProgressBar.vue";
import SolidIcon from "./SolidIcon.vue";
import StickDevice from "./StickDevice.vue";
import StickFirmware from "./StickFirmware.vue";
import StickWarnings from "./StickWarnings.vue";
import SyncProgress from "./SyncProgress.vue";

const props = defineProps<{ stick: Stick }>();
const state = computed(() => stateOf(props.stick));
/** The color of the bar. Problems come before new firmware. */
const color = computed(() => {
  if (state.value.type && state.value.type !== "good") return state.value.type;
  return props.stick.newFirmware ? "new" : null;
});
/** On a phone, a card is closed until somebody clicks its name. A new stick is open, to show its pairing code. */
const isExpanded = shallowRef(pairCodes.has(props.stick.id));
const isOpen = computed(() => !isNarrow.value || isExpanded.value);
/** The part of the storage that is used, from 0 to 1. */
const used = computed(() => {
  const { totalBytes, freeBytes } = props.stick;
  return totalBytes && freeBytes !== null ? 1 - freeBytes / totalBytes : null;
});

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
  <article class="card stick">
    <!-- The bar only has a color if the stick needs attention. Otherwise that one would not stand out. -->
    <div class="band" :class="color && `is-${color}`">
      <button v-if="isNarrow" type="button" class="expand" :aria-expanded="isOpen" @click="isExpanded = !isExpanded">
        <SolidIcon name="usb" :size="32" />
        <span class="band-text">
          <span class="stick-name">{{ stick.name }}</span>
          <span class="state" :class="state.type === 'good' && !color && 'good'"><SolidIcon v-if="state.type" :name="state.icon" :size="18" />{{ state.text }}</span>
          <span v-if="!isOpen && stick.newFirmware && !stick.firmwareUpdate" class="small">Firmware {{ stick.newFirmware.version }} is available</span>
        </span>
        <LineIcon name="open" />
      </button>
      <SolidIcon v-if="!isNarrow" name="usb" :size="32" />
      <div v-if="!isNarrow" class="band-text">
        <EditableText
          :action="`Rename ${stick.name}`" label="New name" :value="stick.name" required maxlength="60"
          :save="(name) => updateStick(stick, { name }, `Renamed to ${name}`)"
        >
          <h3>{{ stick.name }}</h3>
          <template #tools>
            <IconButton v-if="stick.paired" icon="pair" :label="`Pair ${stick.name} again`" @click="act(() => newPairCode(stick))" />
            <IconButton icon="delete" :label="`Remove ${stick.name}`" @click="remove" />
          </template>
        </EditableText>
        <p class="state" :class="state.type === 'good' && !color && 'good'"><SolidIcon v-if="state.type" :name="state.icon" :size="18" />{{ state.text }}</p>
      </div>
    </div>
    <template v-if="isOpen">
    <PairingCode :stick="stick" />
    <SyncProgress v-if="stick.progress" :progress="stick.progress" />
    <StickWarnings :stick="stick" />
    <StickFirmware v-if="stick.paired" :stick="stick" />
    <section class="part">
      <div class="contents">
        <div>
          <div>{{ count(stick.fileCount, "file") }}, {{ formatBytes(stick.fileBytes) }}</div>
          <div class="small muted name" :title="contents">{{ contents }}</div>
        </div>
      </div>
      <div class="actions">
        <a class="button" :href="`#sticks/${stick.id}`" :aria-label="`Choose files for ${stick.name}`">Choose files</a>
        <button v-if="stick.device" type="button" :title="`Open the page of ${stick.name}`" :aria-label="`Open stick ${stick.name}`" @click="openStick(stick, addressOf(stick.device))">Open stick<LineIcon name="visit" /></button>
      </div>
      <div class="contents"><span>Mirror the whole server</span><MirrorSwitch :stick="stick" /></div>
      <p v-if="stick.ownFiles?.count" class="small muted">{{ count(stick.ownFiles.count, "other file") }} on the stick</p>
    </section>
    <section v-if="stick.paired" class="part storage" :class="used !== null && used > .9 && 'is-warn'">
      <template v-if="used !== null">
        <ProgressBar label="Space used" :part="used" />
        <p class="small muted">{{ formatBytes(stick.freeBytes!) }} free of {{ formatBytes(stick.totalBytes!) }}</p>
      </template>
      <p v-else class="small muted">You can see the storage space after the first sync.</p>
    </section>
    <section v-if="facts.length" class="part">
      <dl class="facts">
        <div v-for="[label, value] in facts" :key="label!"><dt>{{ label }}</dt><dd>{{ value }}</dd></div>
      </dl>
      <MockStick v-if="stick.paired && isMock(stick)" :stick="stick" />
    </section>
    <section class="part">
      <StickDevice v-if="stick.device" :stick="stick" :device="stick.device" />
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
    </section>
    <section v-if="isNarrow" class="part manage">
      <EditableText
        :action="`Rename ${stick.name}`" label="New name" :value="stick.name" required maxlength="60"
        :save="(name) => updateStick(stick, { name }, `Renamed to ${name}`)"
      >
        <span class="muted">Manage this stick</span>
        <template #tools>
          <IconButton v-if="stick.paired" icon="pair" :label="`Pair ${stick.name} again`" @click="act(() => newPairCode(stick))" />
          <IconButton icon="delete" :label="`Remove ${stick.name}`" @click="remove" />
        </template>
      </EditableText>
    </section>
    </template>
  </article>
</template>

<style>
.stick { display: grid; grid-template-columns: minmax(0, 1fr); gap: var(--space-4); }
.band { display: flex; align-items: center; gap: var(--space-3); min-width: 0; min-height: 56px; margin: calc(-1 * var(--space-4)) calc(-1 * var(--space-4)) 0; padding: var(--space-2) var(--space-2) var(--space-3) var(--space-4); background: var(--soft); }
.band[class*="is-"] { background: var(--fill); color: var(--ink); }
.band[class*="is-"] .editable button.icon { color: inherit; }
.band form.edit input { font: 700 20px/24px var(--font-title); }
.band + section.part { padding-top: 0; border-top: 0; }
.band-text { flex: 1; min-width: 0; }
.band .editable h3 { flex: 1; }
.state { display: flex; align-items: center; gap: 6px; font-weight: 600; line-height: 20px; }
.storage { gap: var(--space-1); }
.base .hint { display: none; margin-top: 4px; }
.base:has(form) .hint { display: block; }
.contents { display: flex; align-items: center; gap: 10px; }
.contents > :first-child { flex: 1; min-width: 0; }
.actions > * { padding-inline: 8px; white-space: nowrap; }
.actions { display: grid; grid-auto-flow: column; grid-auto-columns: 1fr; gap: var(--space-2); }
.facts { grid-template-columns: repeat(2, minmax(0, 1fr)); }
.facts dd::first-letter { text-transform: uppercase; }

.expand { flex: 1; justify-content: flex-start; gap: var(--space-3); min-width: 0; min-height: 72px; padding: var(--space-3) var(--space-4); border: 0; background: none; color: inherit; font-weight: 400; text-align: left; }
.expand:hover { background: none; }
.expand .line-icon { transition: transform .2s; }
.expand[aria-expanded=true] .line-icon { transform: rotate(180deg); }
.stick-name { display: block; font: 700 20px/24px var(--font-title); overflow-wrap: anywhere; }
.manage .editable > span { flex: 1; }

@media (max-width: 560px) {
  .band:not(:has(> form)) { padding: 0; }
  .band:last-child { margin-bottom: calc(-1 * var(--space-4)); }
  .sticks { gap: var(--space-2); }
}
</style>
