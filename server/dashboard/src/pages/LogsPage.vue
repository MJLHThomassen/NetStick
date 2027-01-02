<script setup lang="ts">
// What happened on the server, newest first.
import { computed, onBeforeUnmount, onMounted, shallowRef, watch } from "vue";
import type { LogLine } from "../../../src/types.ts";
import EmptyBox from "../components/EmptyBox.vue";
import LineIcon from "../components/LineIcon.vue";
import SolidIcon from "../components/SolidIcon.vue";
import { messageOf } from "../lib/format.ts";
import { api, showToast } from "../store.ts";

const REFRESH_MS = 3000;

const lines = shallowRef<LogLine[]>([]);
const hasMore = shallowRef(false);
const isLoaded = shallowRef(false);
const onlyProblems = shallowRef(false);
const search = shallowRef("");
let timer: ReturnType<typeof setTimeout> | undefined;
/** Changes when the filter changes, so an old answer is not used. */
let round = 0;

/** The times in the file are in the time zone of this device, like on the page. */
const FILE_URL = `/api/logs/file?zone=${encodeURIComponent(Intl.DateTimeFormat().resolvedOptions().timeZone)}`;
const dayOf = (at: number) => new Date(at).toLocaleDateString(undefined, { weekday: "long", day: "numeric", month: "long" });
const timeOf = (at: number) => new Date(at).toLocaleTimeString(undefined, { hour: "2-digit", minute: "2-digit", second: "2-digit" });

const days = computed(() => {
  const found: { day: string; lines: LogLine[] }[] = [];
  for (const line of lines.value) {
    const day = dayOf(line.at);
    if (found.at(-1)?.day !== day) found.push({ day, lines: [] });
    found.at(-1)!.lines.push(line);
  }
  return found;
});

/** Get log lines from the server with the current filter. */
function load(range: { after?: number; before?: number }) {
  const query = new URLSearchParams({ search: search.value.trim(), problems: onlyProblems.value ? "1" : "" });
  for (const [key, id] of Object.entries(range)) query.set(key, String(id));
  return api<{ lines: LogLine[]; hasMore: boolean }>("GET", `/api/logs?${query}`);
}

/** Load the newest lines. */
async function reload() {
  const mine = ++round;
  const answer = await load({});
  if (mine !== round) return;
  lines.value = answer.lines;
  hasMore.value = answer.hasMore;
  isLoaded.value = true;
}

/** Add the lines that are new since the last time. */
async function addNew() {
  const mine = round;
  const newest = lines.value[0];
  if (!newest) return reload();
  const answer = await load({ after: newest.id });
  if (mine !== round) return;
  // With too many new lines there would be a gap, so start again.
  if (answer.hasMore) return reload();
  if (answer.lines.length) lines.value = [...answer.lines, ...lines.value];
}

async function showOlder() {
  const mine = round;
  try {
    const answer = await load({ before: lines.value.at(-1)!.id });
    if (mine !== round) return;
    lines.value = [...lines.value, ...answer.lines];
    hasMore.value = answer.hasMore;
  } catch (error) {
    showToast(messageOf(error));
  }
}

/** Look for new lines every few seconds. */
async function follow() {
  await addNew().catch(() => {}); // try again the next time
  timer = setTimeout(follow, REFRESH_MS);
}

watch([onlyProblems, search], () => void reload().catch((error) => showToast(messageOf(error))));
onMounted(follow);
onBeforeUnmount(() => {
  clearTimeout(timer);
  timer = undefined;
  round++;
});
</script>

<template>
  <div class="stack page logs">
    <h2 class="page-title">Logs</h2>
    <div class="row">
      <div class="tabs" role="group" aria-label="Which lines to show">
        <button type="button" :aria-pressed="!onlyProblems" @click="onlyProblems = false">All</button>
        <button type="button" :aria-pressed="onlyProblems" @click="onlyProblems = true">Problems</button>
      </div>
      <input v-model="search" type="search" placeholder="Search" aria-label="Search the logs">
      <a class="button" :href="FILE_URL" download title="Download all logs" aria-label="Download all logs"><LineIcon name="download" /><span>Download</span></a>
    </div>
    <section v-for="{ day, lines: inDay } in days" :key="day">
      <h3>{{ day }}</h3>
      <ol class="log">
        <li v-for="line in inDay" :key="line.id" :class="{ 'is-warn': line.level === 'warning', 'is-bad': line.level === 'error' }">
          <time class="small muted">{{ timeOf(line.at) }}</time>
          <span class="part small muted">{{ line.part }}</span>
          <div class="text">
            <SolidIcon v-if="line.level !== 'info'" :name="line.level === 'error' ? 'cross' : 'warning'" />
            <div>{{ line.text }}<details v-if="line.details" class="small"><summary>Details</summary><pre>{{ line.details }}</pre></details></div>
          </div>
        </li>
      </ol>
    </section>
    <button v-if="hasMore" type="button" class="older" @click="showOlder">Show older lines</button>
    <EmptyBox v-if="isLoaded && !lines.length" icon="check">{{ search.trim() ? "No lines with this text." : onlyProblems ? "No problems." : "Nothing happened yet." }}</EmptyBox>
  </div>
</template>

<style>
.logs input[type=search] { flex: 1; width: 0; min-width: 0; }
.logs section { display: grid; grid-template-columns: minmax(0, 1fr); gap: var(--space-2); }
.logs .older { justify-self: center; }
.log { margin: 0; padding: 0; border: 1px solid var(--border); background: var(--surface); list-style: none; }
.log li { display: grid; grid-template-columns: 76px 76px minmax(0, 1fr); align-items: baseline; gap: 0 var(--space-3); padding: 7px var(--space-4); background: var(--tint); }
.log li + li { border-top: 1px solid var(--border); }
.log time { font-variant-numeric: tabular-nums; }
.log .text { display: flex; align-items: baseline; gap: var(--space-2); overflow-wrap: anywhere; }
.log .text > div { min-width: 0; }
.log .text > svg { position: relative; top: 3px; flex: none; width: 18px; height: 18px; color: var(--line); }
.log summary { cursor: pointer; }
.log pre { margin: 4px 0; overflow-x: auto; }

@media (max-width: 560px) {
  .logs .button span { display: none; }
  .logs .button { width: var(--control-size); padding: 0; }
  .log li { grid-template-columns: auto minmax(0, 1fr); padding: var(--space-2) var(--space-3); }
  .log .text { grid-column: 1 / -1; }
}
</style>
