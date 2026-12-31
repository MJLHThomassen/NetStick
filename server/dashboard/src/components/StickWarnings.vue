<script setup lang="ts">
// Messages about what is wrong with a stick or its files.
import { computed } from "vue";
import type { Stick } from "../../../src/types.ts";
import { count, formatBytes } from "../lib/format.ts";
import { stateOf } from "../lib/stick-state.ts";
import NoticeBox from "./NoticeBox.vue";

const props = defineProps<{ stick: Stick }>();
const state = computed(() => stateOf(props.stick));
</script>

<template>
  <NoticeBox v-if="state.help" :type="state.type === 'bad' ? 'bad' : 'warn'">{{ state.help }}</NoticeBox>
  <NoticeBox v-if="stick.totalBytes !== null && stick.fileBytes > stick.totalBytes" type="warn">
    <strong>This doesn't fit.</strong> You chose {{ formatBytes(stick.fileBytes) }}, but the stick holds {{ formatBytes(stick.totalBytes) }}.
  </NoticeBox>
  <NoticeBox v-if="stick.skipped.length" type="warn">
    <details>
      <summary>{{ count(stick.skipped.length, "file") }} can't be synced</summary>
      <ul class="small">
        <li v-for="{ path, reason } in stick.skipped.slice(0, 100)" :key="path">{{ path }}: {{ reason }}</li>
      </ul>
    </details>
  </NoticeBox>
</template>
