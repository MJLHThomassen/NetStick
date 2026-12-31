<script setup lang="ts">
// Shows a file with its details. This is a window on a computer and a page on a phone.
import { onBeforeUnmount, onMounted } from "vue";
import BaseDialog from "./BaseDialog.vue";
import FilePage from "./FilePage.vue";

const props = defineProps<{
  label: string;
  facts: [label: string, value: string][];
  /** True if the file can't be closed now. */
  locked?: boolean;
}>();
const emit = defineEmits<{ close: []; blocked: [] }>();
const isPage = matchMedia("(max-width: 760px), (max-height: 500px)").matches;

// Add a step to the browser history, so the back button closes the file.
const addStep = () => history.pushState({ file: true }, "");
const hasStep = () => history.state?.file === true;

function goneBack() {
  if (hasStep()) return;
  if (!props.locked) return emit("close");
  addStep();
  emit("blocked");
}
onMounted(() => {
  addStep();
  addEventListener("popstate", goneBack);
});
onBeforeUnmount(() => {
  removeEventListener("popstate", goneBack);
  if (hasStep()) history.back();
});

function close() {
  if (props.locked) emit("blocked");
  else emit("close");
}
</script>

<template>
  <component :is="isPage ? FilePage : BaseDialog" :label="label" large @close="close">
    <div class="file-view" :class="{ 'on-page': isPage }">
      <div class="stage"><slot name="preview" /></div>
      <div class="details">
        <div class="title"><slot name="title" /></div>
        <dl>
          <div v-for="[name, value] in facts" :key="name"><dt>{{ name }}</dt><dd>{{ value }}</dd></div>
        </dl>
        <slot />
        <div class="row actions">
          <slot name="actions" />
          <template v-if="!isPage">
            <span class="spacer"></span>
            <button type="button" @click="close">Close</button>
          </template>
        </div>
      </div>
    </div>
  </component>
</template>

<style>
.file-view { display: grid; gap: var(--space-5); min-height: 0; }
.stage { display: flex; flex-direction: column; gap: var(--space-3); min-width: 0; min-height: 0; }
.details { display: flex; flex-direction: column; gap: var(--space-4); min-width: 0; min-height: 0; }
.details dl { grid-template-columns: repeat(2, minmax(0, 1fr)); }

/* In a window everything fits on the screen. Only a long text or a long list of sticks can scroll. */
.file-view:not(.on-page) { grid-template: minmax(0, 1fr) / minmax(0, 1fr) 384px; height: 100%; }
.file-view:not(.on-page) .details > .part { flex: 0 1 auto; grid-template-rows: auto minmax(0, 1fr); min-height: 88px; }
.file-view:not(.on-page) .details > .part .checks { max-height: none; }
.file-view:not(.on-page) .details > :not(.part) { flex: none; }
.file-view:not(.on-page) .actions { margin-top: auto; }

.file-view.on-page .details { display: contents; }
.file-view.on-page .title { order: -1; }
.file-view.on-page .checks { max-height: none; }
</style>
