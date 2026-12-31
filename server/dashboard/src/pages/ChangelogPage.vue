<script setup lang="ts">
import { onMounted } from "vue";
import { versions } from "../lib/changelog.ts";
import { session } from "../store.ts";

// The library can be scrolled down.
onMounted(() => scrollTo(0, 0));
</script>

<template>
  <div class="stack page changelog">
    <h2 class="page-title">What's new</h2>
    <section v-for="{ version, changes } in versions" :key="version" class="card">
      <h3>{{ version }}<span v-if="version === session.version" class="small muted">Your version</span></h3>
      <ul><li v-for="change in changes" :key="change">{{ change }}</li></ul>
    </section>
  </div>
</template>

<style>
.changelog { max-width: 720px; margin: 0 auto; }
.changelog h3 { display: flex; align-items: baseline; gap: var(--space-3); }
.changelog ul { margin: var(--space-2) 0 0; padding-left: 20px; }
.changelog li + li { margin-top: 4px; }
</style>
