<script setup lang="ts">
// The menu of the library on a phone: how it shows and sorts files, and the trash.
import { useTemplateRef } from "vue";
import { LAYOUTS } from "../lib/layouts.ts";
import { useMenu } from "../lib/menu.ts";
import { type Layout, layout, library, setLayout } from "../store.ts";
import LineIcon from "./LineIcon.vue";
import SortChoices from "./SortChoices.vue";

const area = useTemplateRef("area");
const { isOpen, toggle, escape } = useMenu(area);

function choose(value: Layout) {
  setLayout(value);
  escape();
}
</script>

<template>
  <div ref="area" class="tools library-menu">
    <button type="button" class="icon" title="More" aria-label="More" aria-haspopup="true" :aria-expanded="isOpen" @click="toggle"><LineIcon name="more" /></button>
    <div v-if="isOpen" class="menu" role="group" aria-label="More" @keydown.esc.prevent="escape">
      <p class="small muted">Show files as</p>
      <button v-for="{ value, icon, label } in LAYOUTS" :key="value" type="button" :aria-pressed="layout === value" @click="choose(value)">
        <LineIcon :name="icon" />{{ label }}<LineIcon v-if="layout === value" name="save" class="end" />
      </button>
      <div class="part"><SortChoices /></div>
      <a class="item part" href="#trash"><LineIcon name="delete" />Trash<span v-if="library.trashCount" class="muted end">{{ library.trashCount }}</span></a>
    </div>
  </div>
</template>

<style>
.library-menu .icon[aria-expanded=true] { background: var(--soft); }
/* The button is not at the edge, so put the menu under the whole row. */
.library-title { position: relative; }
.tools.library-menu { position: static; }
.library-menu .menu { right: 0; }
.library-menu .end { margin-left: auto; }
.library-menu .part { margin-top: var(--space-2); border-top: 1px solid var(--border); }
</style>
