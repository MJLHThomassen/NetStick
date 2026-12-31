<script setup lang="ts">
// A button that opens a list of folders. One click moves the item to that folder.
import { computed, shallowRef, useTemplateRef } from "vue";
import { useMenu } from "../lib/menu.ts";
import type { Item, Kind } from "../../../src/tree.ts";
import { move, tree } from "../store.ts";
import IconButton from "./IconButton.vue";
import ItemIcon from "./ItemIcon.vue";

const props = defineProps<{ kind: Kind; item: Item }>();
const right = shallowRef(0);
const tools = useTemplateRef("tools");
const menu = useTemplateRef("menu");
const { isOpen, toggle, hide, escape } = useMenu(tools);

const places = computed(() => {
  const list: { id: number | null; name: string; depth: number }[] = [{ id: null, name: "Root", depth: 0 }];
  const walk = (parentId: number | null, depth: number) => {
    for (const { id, name } of tree.value.foldersIn(parentId)) {
      if (props.kind === "folder" && id === props.item.id) continue;
      list.push({ id, name, depth });
      walk(id, depth + 1);
    }
  };
  walk(null, 0);
  return list;
});
const here = computed(() => tree.value.parentOf(props.kind, props.item.id));

async function show() {
  right.value = 0;
  await toggle();
  if (!isOpen.value) return;
  // Keep the menu inside the page or dialog.
  const area = (tools.value!.closest("dialog") ?? document.body).getBoundingClientRect();
  const { left } = menu.value!.getBoundingClientRect();
  if (left < area.left + 12) right.value = left - area.left - 12;
}

function choose(id: number | null) {
  hide();
  void move(props.kind, props.item, id);
}
</script>

<template>
  <span ref="tools" class="tools">
    <IconButton icon="move" :label="`Move ${item.name}`" aria-haspopup="true" :aria-expanded="isOpen" @click="show" />
    <div v-if="isOpen" ref="menu" class="menu" role="group" :aria-label="`Move ${item.name} to`" :style="{ right: `${right}px` }" @keydown.esc.prevent="escape">
      <p class="small muted">Move to</p>
      <div class="places">
        <button
          v-for="place in places" :key="place.id ?? 0" type="button" :disabled="place.id === here"
          :style="{ paddingLeft: `${12 + place.depth * 20}px` }" @click="choose(place.id)"
        >
          <ItemIcon />
          <span>{{ place.name }}<span v-if="place.id === here" class="small"> (it is here now)</span></span>
        </button>
      </div>
    </div>
  </span>
</template>

<style>
.menu .places { max-height: 270px; overflow: auto; }
</style>
