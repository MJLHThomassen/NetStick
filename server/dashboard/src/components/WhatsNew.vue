<script setup lang="ts">
// What is new in this version. It is in the library after an update, until somebody closes it.
import { computed, shallowRef } from "vue";
import { saveSeenVersion, seenVersion, versions } from "../lib/changelog.ts";
import { session } from "../store.ts";
import IconButton from "./IconButton.vue";

const seen = shallowRef(seenVersion());
const news = computed(() => (seen.value === session.version ? undefined : versions.find(({ version }) => version === session.version)));

function close() {
  saveSeenVersion(session.version!);
  seen.value = session.version!;
}
</script>

<template>
  <section v-if="news" class="whats-new is-new">
    <div class="row">
      <h2>New in {{ news.version }}</h2>
      <span class="spacer"></span>
      <IconButton icon="cancel" label="Close what's new" @click="close" />
    </div>
    <ul><li v-for="change in news.changes" :key="change">{{ change }}</li></ul>
    <a href="#changelog">All changes</a>
  </section>
</template>

<style>
.whats-new { padding: var(--space-2) var(--space-2) var(--space-3) var(--space-4); background: var(--tint); }
.whats-new ul { margin: 0 0 var(--space-2); padding-left: 20px; }
.whats-new a { color: var(--accent); }
</style>
