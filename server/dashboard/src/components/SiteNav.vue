<script setup lang="ts">
// The tabs at the top. The Sticks tab shows how many sticks have a problem.
import { computed, onBeforeUnmount } from "vue";
import { count } from "../lib/format.ts";
import { stateOf } from "../lib/stick-state.ts";
import { page, sticks, sticksWithOldFirmware, watchSticks } from "../store.ts";

const failed = computed(() => sticks.value.filter((stick) => stateOf(stick).type === "bad").length);
const problem = computed(() => `${count(failed.value, "stick")} with a problem`);
const updates = computed(() => sticksWithOldFirmware.value.length);
const news = computed(() => `New firmware for ${count(updates.value, "stick")}`);
onBeforeUnmount(watchSticks());
</script>

<template>
  <nav>
    <a href="#library" :aria-current="page.name === 'library' || page.name === 'trash' ? 'page' : undefined">Library</a>
    <a href="#sticks" :aria-current="page.name === 'sticks' ? 'page' : undefined">
      Sticks<span v-if="failed" class="badge is-bad" role="img" :title="problem" :aria-label="problem">{{ failed }}</span>
      <span v-if="updates" class="badge is-new" role="img" :title="news" :aria-label="news">{{ updates }}</span>
    </a>
    <a href="#logs" :aria-current="page.name === 'logs' ? 'page' : undefined">Logs</a>
  </nav>
</template>

<style>
nav { display: flex; align-self: stretch; margin-left: var(--space-3); }
nav a { display: flex; align-items: center; gap: 6px; padding: 3px 12px 0; border-bottom: 3px solid transparent; color: var(--muted); text-decoration: none; }
nav a:hover { color: var(--text); }
nav a[aria-current] { border-color: var(--accent); color: var(--text); font-weight: 600; }
nav .badge { min-width: 20px; padding: 0 5px; background: var(--fill); color: var(--ink); font-size: 14px; font-weight: 700; line-height: 20px; text-align: center; }

@media (max-width: 560px) {
  nav { margin-left: 0; }
  nav a { padding: 3px 8px 0; }
}
</style>
