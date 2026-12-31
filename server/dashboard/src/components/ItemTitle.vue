<script setup lang="ts">
// The name of a file or folder, with buttons to rename, move and delete it.
import { computed } from "vue";
import type { Item, Kind } from "../../../src/tree.ts";
import { remove, rename } from "../store.ts";
import EditableText from "./EditableText.vue";
import IconButton from "./IconButton.vue";
import MoveButton from "./MoveButton.vue";

const props = defineProps<{ kind: Kind; item: Item }>();

// Leave the file extension out of the selection.
const selected = computed(() => {
  const dot = props.kind === "file" ? props.item.name.lastIndexOf(".") : -1;
  return dot > 0 ? dot : undefined;
});
</script>

<template>
  <EditableText
    class="item-title" :action="`Rename ${item.name}`" label="New name" :value="item.name" :selected="selected"
    :save="(name) => rename(kind, item, name)" maxlength="95" required
  >
    <h2 v-if="kind === 'file'">{{ item.name }}</h2>
    <strong v-else>{{ item.name }}</strong>
    <template #tools>
      <MoveButton :kind="kind" :item="item" />
      <IconButton icon="delete" :label="`Delete ${item.name}`" @click="remove(kind, item)" />
    </template>
  </EditableText>
</template>

<style>
.editable h2 { overflow-wrap: anywhere; min-width: 0; margin-right: 6px; }
</style>
