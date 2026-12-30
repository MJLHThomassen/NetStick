<script setup lang="ts">
// A button that opens a list of folders. One click moves the item to that folder.
import { computed, nextTick, onBeforeUnmount, shallowRef, useTemplateRef } from "vue";
import type { Item, Kind } from "../lib/tree.ts";
import { move, tree } from "../store.ts";
import FolderIcon from "./FolderIcon.vue";
import IconButton from "./IconButton.vue";

const props = defineProps<{ kind: Kind; item: Item }>();
const open = shallowRef(false);
const right = shallowRef(0);
const tools = useTemplateRef("tools");
const menu = useTemplateRef("menu");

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
  if (open.value) return hide();
  open.value = true;
  right.value = 0;
  document.addEventListener("mousedown", hideOutside);
  await nextTick();
  // Keep the menu inside the page or dialog.
  const area = (tools.value!.closest("dialog") ?? document.body).getBoundingClientRect();
  const { left } = menu.value!.getBoundingClientRect();
  if (left < area.left + 12) right.value = left - area.left - 12;
  menu.value!.querySelector<HTMLElement>("button:enabled")?.focus();
}

function hide() {
  open.value = false;
  document.removeEventListener("mousedown", hideOutside);
}
onBeforeUnmount(hide);

function hideOutside(event: MouseEvent) {
  if (!tools.value!.contains(event.target as Node)) hide();
}

function escape() {
  hide();
  tools.value!.querySelector("button")!.focus();
}

function choose(id: number | null) {
  hide();
  void move(props.kind, props.item, id);
}
</script>

<template>
  <span ref="tools" class="tools">
    <IconButton icon="move" :label="`Move ${item.name}`" aria-haspopup="true" :aria-expanded="open" @click="show" />
    <div v-if="open" ref="menu" class="menu" role="group" :aria-label="`Move ${item.name} to`" :style="{ right: `${right}px` }" @keydown.esc.prevent="escape">
      <p class="small muted">Move to</p>
      <div class="places">
        <button
          v-for="place in places" :key="place.id ?? 0" type="button" :disabled="place.id === here"
          :style="{ paddingLeft: `${12 + place.depth * 20}px` }" @click="choose(place.id)"
        >
          <FolderIcon />
          <span>{{ place.name }}<span v-if="place.id === here" class="small"> (it is here now)</span></span>
        </button>
      </div>
    </div>
  </span>
</template>

<style>
.tools { position: relative; display: inline-flex; flex: none; }
.menu { position: absolute; right: 0; top: 100%; z-index: 5; width: 260px; padding: 8px; font-size: 16px; font-weight: 400; border: 1px solid var(--border); border-radius: 12px; background: var(--surface); box-shadow: 0 8px 24px rgb(0 0 0 / .18); }
.menu p { margin: 4px 12px 6px; }
.menu .places { max-height: 270px; overflow: auto; }
.menu button { display: flex; align-items: center; gap: 10px; width: 100%; min-height: 44px; padding: 0 12px; border: 0; background: none; text-align: left; overflow-wrap: anywhere; }
.menu button:enabled:hover { background: var(--soft); }
</style>
