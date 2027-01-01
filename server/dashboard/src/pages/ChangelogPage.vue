<script setup lang="ts">
// What is new in every version of the server, or of the firmware. The firmware has its own page, with a link on the one of the server.
import { computed, onMounted, watch } from "vue";
import LineIcon from "../components/LineIcon.vue";
import { changesFrom, versions } from "../lib/changelog.ts";
import { count } from "../lib/format.ts";
import { firmwareNotes, loadCableFirmware, page, session, sticks, sticksWithOldFirmware } from "../store.ts";

const showsFirmware = computed(() => page.value.name === "changelog" && page.value.part === "firmware");
const firmwareVersions = computed(() => firmwareNotes.value.map(({ version, text }) => ({ version, changes: changesFrom(text) })));
const shown = computed(() => (showsFirmware.value ? firmwareVersions.value : versions));

/** Say who uses a version. */
function usersOf(version: string): string {
  if (!showsFirmware.value) return version === session.version ? "Your version" : "";
  const names = sticks.value.filter((stick) => stick.firmware === version).map(({ name }) => name);
  return names.length ? `On ${names.join(", ")}` : "";
}

// The page before this one can be scrolled down.
const scrollUp = () => scrollTo(0, 0);
onMounted(() => {
  scrollUp();
  loadCableFirmware().catch(() => {}); // then there is no link to the firmware
});
watch(showsFirmware, scrollUp, { flush: "post" });
</script>

<template>
  <div class="stack page changelog">
    <template v-if="showsFirmware">
      <a class="up" href="#changelog"><LineIcon name="back" />What's new in the server</a>
      <h2 class="page-title">What's new in the stick firmware</h2>
    </template>
    <template v-else>
      <h2 class="page-title">What's new in the server</h2>
      <a v-if="firmwareNotes.length" class="card firmware-link" href="#changelog/firmware">
        <span><strong>Stick firmware {{ firmwareNotes[0]!.version }}</strong><br>See what's new in the firmware of your sticks</span>
        <span v-if="sticksWithOldFirmware.length" class="badge is-new">New for {{ count(sticksWithOldFirmware.length, "stick") }}</span>
        <LineIcon name="back" class="forward" />
      </a>
    </template>
    <section v-for="{ version, changes } in shown" :key="version" class="card">
      <h3>{{ version }}<span v-if="usersOf(version)" class="small muted">{{ usersOf(version) }}</span></h3>
      <ul><li v-for="change in changes" :key="change">{{ change }}</li></ul>
    </section>
    <p v-if="showsFirmware && !shown.length" class="muted">The server didn't find any firmware on GitHub.</p>
  </div>
</template>

<style>
.changelog { max-width: 720px; margin: 0 auto; }
.changelog .up { display: inline-flex; align-items: center; gap: var(--space-2); color: var(--accent); }
.firmware-link { display: flex; align-items: center; gap: var(--space-3); color: inherit; text-decoration: none; }
.firmware-link > :first-child { flex: 1; }
.firmware-link:hover { border-color: var(--accent); }
.firmware-link .badge { padding: 2px var(--space-2); background: var(--fill); color: var(--ink); font-weight: 600; }
.firmware-link .forward { transform: scaleX(-1); }
.changelog h3 { display: flex; align-items: baseline; gap: var(--space-3); }
.changelog ul { margin: var(--space-2) 0 0; padding-left: 20px; }
.changelog li + li { margin-top: 4px; }
</style>
