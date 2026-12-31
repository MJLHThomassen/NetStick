<script setup lang="ts">
import { dismiss, replace, uploads } from "../lib/uploads.ts";
import NoticeBox from "./NoticeBox.vue";
import ProgressBar from "./ProgressBar.vue";
</script>

<template>
  <div class="uploads" aria-live="polite">
    <div v-for="upload in uploads" :key="upload.id" class="upload">
      <NoticeBox v-if="upload.problem" type="bad">
        <strong>{{ upload.file.name }}</strong>
        <p>{{ upload.problem }}</p>
        <div class="row">
          <button v-if="upload.canReplace" type="button" :aria-label="`Replace it: ${upload.file.name}`" @click="replace(upload)">Replace it</button>
          <button type="button" class="quiet" :aria-label="`Dismiss the message about ${upload.file.name}`" @click="dismiss(upload)">Dismiss</button>
        </div>
      </NoticeBox>
      <template v-else>
        <div class="upload-name"><span class="name">{{ upload.file.name }}</span><span class="muted">{{ upload.progress === null ? "Waiting" : `${Math.round(upload.progress * 100)}%` }}</span></div>
        <ProgressBar :label="`Uploading ${upload.file.name}`" :part="upload.progress ?? 0" />
      </template>
    </div>
  </div>
</template>

<style>
.uploads { display: grid; gap: var(--space-3); }
.uploads:empty { display: none; }
.upload { min-width: 0; }
.upload-name { display: flex; justify-content: space-between; gap: 10px; }
</style>
