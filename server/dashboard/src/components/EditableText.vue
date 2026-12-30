<script setup lang="ts">
// A text with a pencil. Click the pencil to edit the text in place.
import { nextTick, shallowRef, useTemplateRef } from "vue";
import EditBox from "./EditBox.vue";
import IconButton from "./IconButton.vue";

defineOptions({ inheritAttrs: false });
const props = defineProps<{
  /** Text for the pencil button. */
  action: string;
  label: string;
  value: string;
  selected?: number;
  /** Save the new text. Returns false if that failed. */
  save: (text: string) => Promise<boolean>;
}>();
const editing = shallowRef(false);
const pencil = useTemplateRef("pencil");

async function stop() {
  editing.value = false;
  await nextTick();
  (pencil.value?.$el as HTMLElement | undefined)?.focus();
}

async function submit(text: string) {
  if (await props.save(text)) await stop();
}
</script>

<template>
  <div class="editable">
    <EditBox v-if="editing" v-bind="$attrs" :label="label" :value="value" :selected="selected" @save="submit" @cancel="stop" />
    <template v-else>
      <slot />
      <IconButton ref="pencil" icon="rename" :label="action" @click="editing = true" />
      <slot name="tools" />
    </template>
  </div>
</template>

<style>
.editable { display: flex; align-items: center; min-height: 40px; min-width: 0; overflow-wrap: anywhere; }
.editable form { flex: 1; }
</style>
