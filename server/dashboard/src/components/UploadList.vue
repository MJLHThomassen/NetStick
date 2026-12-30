<script setup lang="ts">
import { dismiss, replace, uploads } from "../lib/uploads.ts";
</script>

<template>
  <div class="uploads" aria-live="polite">
    <div v-for="upload in uploads" :key="upload.id" class="upload">
      <span class="name">{{ upload.file.name }}</span>
      <span v-if="upload.problem" class="row error">
        {{ upload.problem }}
        <button v-if="upload.canReplace" type="button" @click="replace(upload)">Replace it</button>
        <button type="button" class="quiet" @click="dismiss(upload)">Dismiss</button>
      </span>
      <template v-else>
        <span class="muted">{{ upload.progress === null ? "Waiting" : `${Math.round(upload.progress * 100)}%` }}</span>
        <progress max="1" :value="upload.progress ?? 0"></progress>
      </template>
    </div>
  </div>
</template>

<style>
.uploads { display: grid; gap: 6px; }
.upload { display: grid; grid-template-columns: minmax(0, 1fr) auto; gap: 2px 10px; font-size: 14px; }
.upload progress { grid-column: 1 / -1; }
</style>
