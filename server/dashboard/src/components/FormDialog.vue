<script setup lang="ts">
// A dialog with a form. It stays open if saving fails.
import { onMounted, shallowRef, useTemplateRef } from "vue";
import { messageOf } from "../lib/format.ts";
import BaseDialog from "./BaseDialog.vue";

const props = defineProps<{ title: string; action: string; save: () => Promise<unknown> }>();
const emit = defineEmits<{ close: [] }>();
const form = useTemplateRef("form");
const problem = shallowRef("");
const busy = shallowRef(false);
onMounted(() => form.value!.querySelector("input")?.select());

async function submit() {
  busy.value = true;
  try {
    await props.save();
    emit("close");
  } catch (error) {
    problem.value = messageOf(error);
  }
  busy.value = false;
}
</script>

<template>
  <BaseDialog :label="title" @close="emit('close')">
    <h2>{{ title }}</h2>
    <form ref="form" class="stack" @submit.prevent="submit">
      <slot />
      <p class="error" role="alert">{{ problem }}</p>
      <div class="row">
        <span class="spacer"></span>
        <button type="button" @click="emit('close')">Cancel</button>
        <button class="primary" :disabled="busy">{{ action }}</button>
      </div>
    </form>
  </BaseDialog>
</template>
