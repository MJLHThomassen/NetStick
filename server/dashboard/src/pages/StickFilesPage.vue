<script setup lang="ts">
import { onBeforeUnmount, shallowRef } from "vue";
import type { Stick } from "../../../src/types.ts";
import FileTree from "../components/FileTree.vue";
import MirrorSwitch from "../components/MirrorSwitch.vue";
import OwnFiles from "../components/OwnFiles.vue";
import StickStatus from "../components/StickStatus.vue";
import StickWarnings from "../components/StickWarnings.vue";
import { count, formatBytes } from "../lib/format.ts";
import { watchSticks } from "../store.ts";

defineProps<{ stick: Stick }>();
const find = shallowRef("");
const onlyOnStick = shallowRef(false);
onBeforeUnmount(watchSticks());
</script>

<template>
  <div class="stack">
    <div class="row">
      <div class="crumbs"><a href="#sticks">Sticks</a><span aria-hidden="true">/</span><strong>{{ stick.name }}</strong></div>
      <span class="spacer"></span>
      <div class="total">
        <strong>{{ count(stick.fileCount, "file") }}, {{ formatBytes(stick.fileBytes) }}</strong>
        <div v-if="stick.totalBytes !== null" class="small muted">The stick holds {{ formatBytes(stick.totalBytes) }}</div>
      </div>
    </div>
    <div v-if="stick.progress" class="card"><StickStatus :stick="stick" /></div>
    <StickWarnings :stick="stick" />
    <div class="card contents">
      <div>
        <strong>Mirror the whole server</strong>
        <p class="small muted">Put all files and folders on this stick, and everything you add later. You can still leave files out below.</p>
      </div>
      <MirrorSwitch :stick="stick" />
    </div>
    <div class="finder">
      <input v-model="find" type="search" placeholder="Search files and folders" aria-label="Search files and folders">
      <div class="tabs" role="group" aria-label="Show">
        <button type="button" :aria-pressed="!onlyOnStick" @click="onlyOnStick = false">All</button>
        <button type="button" :aria-pressed="onlyOnStick" @click="onlyOnStick = true">On this stick</button>
      </div>
    </div>
    <FileTree :stick="stick" :find="find" :only-on-stick="onlyOnStick" />
    <p class="small muted">
      {{ stick.mirror
        ? "Untick a file or folder to leave it out of the mirror. If you leave out a folder, new files in it are left out too."
        : "If you choose a folder, new files in it are added too." }}
      Root is for files that are not in a folder.
    </p>
    <OwnFiles :stick="stick" :find="find" />
  </div>
</template>

<style>
.total { padding: 0 8px; text-align: right; }
.finder { display: flex; flex-wrap: wrap; align-items: center; gap: 10px; }
.finder input { flex: 1 1 200px; width: auto; min-height: 46px; background: var(--surface); border-color: var(--muted); }
.tabs { display: flex; padding: 3px; border-radius: 10px; background: light-dark(#e4e7ec, #24282f); }
.tabs button { min-height: 40px; border: 0; background: none; color: var(--muted); }
.tabs button[aria-pressed=true] { background: light-dark(#fff, #3a404a); color: var(--text); font-weight: 600; }

@media (max-width: 560px) {
  .total { text-align: left; }
}
</style>
