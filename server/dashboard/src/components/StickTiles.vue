<script setup lang="ts">
// The state of your sticks in one look. Click a tile to choose the files for that stick.
import { computed, onBeforeUnmount } from "vue";
import { count } from "../lib/format.ts";
import { byUrgency, stateOf } from "../lib/stick-state.ts";
import { sticks, watchSticks } from "../store.ts";
import SolidIcon from "./SolidIcon.vue";

const MAX_TILES = 5;
/** With too many sticks, the last tile goes to the page with all sticks. */
const shown = computed(() => (sticks.value.length > MAX_TILES ? byUrgency(sticks.value).slice(0, MAX_TILES - 1) : sticks.value));
const more = computed(() => sticks.value.length - shown.value.length);
const tiles = computed(() => shown.value.map((stick) => ({ stick, state: stateOf(stick) })));
onBeforeUnmount(watchSticks());
</script>

<template>
  <div class="stick-tiles">
    <a
      v-for="{ stick, state } in tiles" :key="stick.id" class="stick-tile" :class="state.type && `is-${state.type}`"
      :href="stick.paired ? `#sticks/${stick.id}` : '#sticks'"
    >
      <SolidIcon :name="state.icon" :size="36" />
      <span><strong class="name" :title="stick.name">{{ stick.name }}</strong>{{ state.text }}</span>
    </a>
    <a v-if="more" class="stick-tile" href="#sticks">
      <SolidIcon name="usb" :size="36" />
      <span><strong class="name">{{ count(more, "more stick") }}</strong>See all sticks</span>
    </a>
  </div>
</template>

<style>
.stick-tiles { display: grid; grid-template-columns: repeat(auto-fit, minmax(170px, 1fr)); gap: var(--space-2); }
.stick-tile { display: flex; align-items: center; gap: var(--space-3); min-height: 80px; padding: var(--space-3) var(--space-4); background: var(--soft); color: var(--text); line-height: 20px; text-decoration: none; }
.stick-tile[class*="is-"] { background: var(--fill); color: var(--ink); }
.stick-tile:hover strong { text-decoration: underline; text-underline-offset: 3px; }
.stick-tile > span { min-width: 0; }
.stick-tile strong { font: 700 24px/28px var(--font-title); }

@media (max-width: 560px) {
  .stick-tiles { grid-template-columns: repeat(2, minmax(0, 1fr)); }
  .stick-tile { gap: var(--space-2); min-height: 64px; padding: var(--space-2) var(--space-3); font-size: 14px; }
  .stick-tile svg { width: 26px; }
}
</style>
