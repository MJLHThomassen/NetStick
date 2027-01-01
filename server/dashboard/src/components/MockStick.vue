<script setup lang="ts">
// How to run a mock stick on a computer, with the download of the script.
import { computed } from "vue";
import type { Stick } from "../../../src/types.ts";
import { httpServer } from "../store.ts";
import LineIcon from "./LineIcon.vue";

const props = defineProps<{
  stick: Stick;
  /** The pairing code, if the stick still has to be paired. */
  code?: string;
}>();
const folder = computed(() => `mock-stick-${props.stick.id}`);
// Node.js doesn't accept the certificate that the server makes itself, so this is never our own https address.
const command = computed(() => ["node mock-stick.mjs", httpServer.value, folder.value, props.code].filter(Boolean).join(" "));
</script>

<template>
  <details class="mock small">
    <summary>{{ code ? "Use a mock stick on your computer" : "Start this mock stick" }}</summary>
    <p>A mock stick is a small program that syncs with a folder on your computer, like a real stick. It opens a window with the screen of the stick, and it has its own page too.</p>
    <ol>
      <li>Install <a href="https://nodejs.org" target="_blank" rel="noopener">Node.js</a> 22 or later.</li>
      <li>
        <a class="button" href="/api/mock-stick" download="mock-stick.mjs" :aria-label="`Download the mock stick for ${stick.name}`">
          <LineIcon name="download" />Download mock-stick.mjs
        </a>
      </li>
      <li>Open a terminal in the folder with the download and run:<code class="command">{{ command }}</code></li>
    </ol>
    <p class="muted">The files go to {{ folder }}/drive. Keep the terminal open. The page of the stick only works on that computer.</p>
  </details>
</template>

<style>
.mock[open] summary { margin-bottom: var(--space-2); }
.mock li a:not(.button) { color: var(--accent); }
.mock ol { display: grid; gap: var(--space-2); margin: var(--space-2) 0; padding-left: 20px; }
/* One click selects the whole command. */
.mock .command { display: block; margin-top: 4px; padding: var(--space-2); background: var(--soft); font-family: var(--font-code); overflow-wrap: anywhere; user-select: all; }
</style>
