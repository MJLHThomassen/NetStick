<script setup lang="ts">
import { onBeforeUnmount, shallowRef } from "vue";
import type { Stick } from "../../../src/types.ts";
import EditBox from "../components/EditBox.vue";
import StickCard from "../components/StickCard.vue";
import { act, api, pairCodes, sticks, watchSticks } from "../store.ts";

const adding = shallowRef(false);
onBeforeUnmount(watchSticks());

function add(name: string) {
  return act(async () => {
    const { stick, pairCode } = await api<{ stick: Stick; pairCode: string }>("POST", "/api/sticks", { name });
    pairCodes.set(stick.id, pairCode);
    adding.value = false;
  });
}
</script>

<template>
  <div class="stack">
    <div class="row">
      <h2>Sticks</h2>
      <span class="spacer"></span>
      <button type="button" class="primary" @click="adding = true">Add stick</button>
    </div>
    <div v-if="sticks.length || adding" class="sticks">
      <StickCard v-for="stick in sticks" :key="stick.id" :stick="stick" />
      <article v-if="adding" class="card stick-title">
        <span class="dot"></span>
        <EditBox label="Name of the new stick" value="" placeholder="Name of the stick" required maxlength="60" @save="add" @cancel="adding = false" />
      </article>
    </div>
    <div v-else class="empty muted">You have no sticks yet. Click Add stick to add one.</div>
  </div>
</template>

<style>
.sticks { display: grid; gap: 16px; grid-template-columns: repeat(auto-fill, minmax(min(100%, 340px), 1fr)); align-items: start; }
</style>
