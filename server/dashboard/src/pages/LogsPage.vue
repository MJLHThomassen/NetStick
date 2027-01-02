<script setup lang="ts">
// What happened on the server. New lines come in through a websocket.
import { computed, onBeforeUnmount, onMounted, shallowRef, watch } from "vue";
import type { LogLevel, LogLine } from "../../../src/types.ts";
import EmptyBox from "../components/EmptyBox.vue";
import LineIcon from "../components/LineIcon.vue";
import SolidIcon from "../components/SolidIcon.vue";
import SortButton from "../components/SortButton.vue";
import TimeRangeButton from "../components/TimeRangeButton.vue";
import { messageOf } from "../lib/format.ts";
import { makeSorting } from "../lib/sort.ts";
import { ANY_TIME, limitsOf } from "../lib/time-range.ts";
import { api, showToast } from "../store.ts";

const RETRY_MS = 3000;
const PAGE_SIZE = 200;
const LEVELS: { level: LogLevel; label: string; heading: string }[] = [
  { level: "info", label: "Info", heading: "Info" },
  { level: "warning", label: "Warning", heading: "Warnings" },
  { level: "error", label: "Error", heading: "Errors" },
];
const sorting = makeSorting("netstick-log-sort", [
  { field: "time", label: "Time", up: "Oldest first", down: "Newest first" },
  { field: "level", label: "Severity", up: "Info first", down: "Errors first" },
]);
const { sort } = sorting;

const lines = shallowRef<LogLine[]>([]);
const hasMore = shallowRef(false);
const isLoaded = shallowRef(false);
const levels = shallowRef<LogLevel[]>(["info", "warning", "error"]);
const range = shallowRef(ANY_TIME);
const search = shallowRef("");
let limit = PAGE_SIZE;
/** The newest line that the server had the last time, also if the filter hides it. */
let newestId: number | undefined;
let socket: WebSocket | undefined;
let timer: ReturnType<typeof setTimeout> | undefined;
let isClosed = false;
/** Changes when the filter changes, so an old answer is not used. */
let round = 0;

/** The times in the file are in the time zone of this device, like on the page. */
const FILE_URL = `/api/logs/file?zone=${encodeURIComponent(Intl.DateTimeFormat().resolvedOptions().timeZone)}`;
const dayOf = (at: number) => new Date(at).toLocaleDateString(undefined, { weekday: "long", day: "numeric", month: "long" });
const timeOf = (at: number) => new Date(at).toLocaleTimeString(undefined, { hour: "2-digit", minute: "2-digit", second: "2-digit", hourCycle: "h23" });
const dateOf = (at: number) => new Date(at).toLocaleDateString(undefined, { day: "numeric", month: "short" });
const infoOf = (level: LogLevel) => LEVELS.find((one) => one.level === level)!;
const isByLevel = computed(() => sort.value.field === "level");

/** The lines below a heading: the day, or the severity if the lines are sorted by that. */
const groups = computed(() => {
  const found: { heading: string; lines: LogLine[] }[] = [];
  for (const line of lines.value) {
    const heading = isByLevel.value ? infoOf(line.level).heading : dayOf(line.at);
    if (found.at(-1)?.heading !== heading) found.push({ heading, lines: [] });
    found.at(-1)!.lines.push(line);
  }
  return found;
});

const emptyText = computed(() => {
  if (!levels.value.length) return "Turn on Info, Warning or Error to see lines.";
  const isFiltered = search.value.trim() || range.value.name !== "any" || levels.value.length < LEVELS.length;
  return isFiltered ? "No lines fit your choices." : "Nothing happened yet.";
});

/** Show or hide the lines with a severity. */
function toggleLevel(level: LogLevel) {
  levels.value = levels.value.includes(level) ? levels.value.filter((one) => one !== level) : [...levels.value, level];
}

/** Get the lines again, if there is something new. */
async function load() {
  const mine = round;
  const query = new URLSearchParams({
    levels: levels.value.join(),
    search: search.value.trim(),
    sort: sort.value.field,
    ascending: sort.value.ascending ? "1" : "",
    limit: String(limit),
    seen: String(newestId ?? ""),
  });
  for (const [key, time] of Object.entries(limitsOf(range.value))) query.set(key, String(time));
  const answer = await api<{ newestId: number; lines: LogLine[] | null; hasMore: boolean }>("GET", `/api/logs?${query}`);
  if (mine !== round || !answer.lines) return;
  ({ newestId, hasMore: hasMore.value } = answer);
  // Keep the lines that came in while we waited for the answer.
  const fresh = lines.value.filter((line) => line.id > answer.newestId);
  lines.value = answer.lines;
  fresh.forEach(addLine);
  isLoaded.value = true;
}

/** Check if a line fits the choices of the user. The server does the same in `Log.list`. */
function fits(line: LogLine): boolean {
  const { from = 0, to = Infinity } = limitsOf(range.value);
  const text = `${line.part}: ${line.text}`.toLowerCase();
  return levels.value.includes(line.level) && line.at >= from && line.at <= to && text.includes(search.value.trim().toLowerCase());
}

/** Compare two lines in the chosen order, like the server does. */
function compare(a: LogLine, b: LogLine): number {
  const byTime = a.at - b.at || a.id - b.id;
  const direction = sort.value.ascending ? 1 : -1;
  if (!isByLevel.value) return byTime * direction;
  const rank = (line: LogLine) => LEVELS.findIndex(({ level }) => level === line.level);
  return (rank(a) - rank(b)) * direction || -byTime;
}

/** Put a new line in its place. */
function addLine(line: LogLine) {
  if (!fits(line) || lines.value.some(({ id }) => id === line.id)) return;
  const next = [...lines.value, line].sort(compare);
  // A line after the last one that we have comes with "Show more lines".
  if (!hasMore.value || next.at(-1) !== line) lines.value = next;
}

/** Load the lines again after a change of the choices. */
function reload() {
  round++;
  newestId = undefined;
  load().catch((error) => showToast(messageOf(error)));
}

function showMore() {
  limit += PAGE_SIZE;
  reload();
}

/** Open the websocket, and get the lines that we missed. This tries again if it closes, so the page also works without it. */
function connect() {
  load().catch(() => {}); // try again the next time
  socket = new WebSocket("/api/logs/live");
  socket.onopen = () => void load().catch(() => {});
  socket.onmessage = ({ data }) => addLine(JSON.parse(data));
  socket.onclose = () => {
    if (!isClosed) timer = setTimeout(connect, RETRY_MS);
  };
}

watch([levels, range, search, sort], () => {
  limit = PAGE_SIZE;
  reload();
});
onMounted(connect);
onBeforeUnmount(() => {
  isClosed = true;
  clearTimeout(timer);
  socket?.close();
  round++;
});
</script>

<template>
  <div class="stack page logs">
    <h2 class="page-title">Logs</h2>
    <div class="row filters">
      <input v-model="search" type="search" placeholder="Search" aria-label="Search the logs">
      <div class="tabs levels" role="group" aria-label="Which lines to show">
        <button v-for="{ level, label } in LEVELS" :key="level" type="button" :aria-pressed="levels.includes(level)" @click="toggleLevel(level)"><LineIcon v-if="levels.includes(level)" name="save" />{{ label }}</button>
      </div>
      <TimeRangeButton v-model="range" />
      <SortButton :sorting="sorting" />
      <a class="button" :href="FILE_URL" download title="Download all logs" aria-label="Download all logs"><LineIcon name="download" /></a>
    </div>
    <section v-for="group in groups" :key="group.heading">
      <h3>{{ group.heading }}</h3>
      <ol class="log" :class="{ 'by-level': isByLevel }">
        <li v-for="line in group.lines" :key="line.id" :class="{ 'is-warn': line.level === 'warning', 'is-bad': line.level === 'error' }">
          <time class="small muted">{{ isByLevel ? `${dateOf(line.at)}, ` : "" }}{{ timeOf(line.at) }}</time>
          <span class="level small"><SolidIcon v-if="line.level !== 'info'" :name="line.level === 'error' ? 'cross' : 'warning'" />{{ infoOf(line.level).label }}</span>
          <span class="part small muted">{{ line.part }}</span>
          <div class="text">{{ line.text }}<details v-if="line.details" class="small"><summary>Details</summary><pre>{{ line.details }}</pre></details></div>
        </li>
      </ol>
    </section>
    <button v-if="hasMore" type="button" class="more" @click="showMore">Show more lines</button>
    <EmptyBox v-if="isLoaded && !lines.length" icon="check">{{ emptyText }}</EmptyBox>
  </div>
</template>

<style>
.logs input[type=search] { flex: 1; width: 0; min-width: 120px; }
.logs section { display: grid; grid-template-columns: minmax(0, 1fr); gap: var(--space-2); }
.logs .more { justify-self: center; }
.logs .filters > .button { width: 44px; padding: 0; }
.levels button { gap: 6px; padding: 6px 12px; }
.levels svg { width: 16px; height: 16px; }
.log { margin: 0; padding: 0; border: 1px solid var(--border); background: var(--surface); list-style: none; }
.log li { display: grid; grid-template-columns: 60px 84px 68px minmax(0, 1fr); align-items: baseline; gap: 0 var(--space-3); padding: 7px var(--space-4); background: var(--tint); }
.log.by-level li { grid-template-columns: 116px 84px 68px minmax(0, 1fr); }
.log li + li { border-top: 1px solid var(--border); }
.log time { font-variant-numeric: tabular-nums; }
.log .level { display: flex; align-items: baseline; gap: 6px; color: var(--line, var(--muted)); }
.log .is-warn .level, .log .is-bad .level { font-weight: 600; }
.log .level svg { position: relative; top: 3px; flex: none; width: 16px; height: 16px; }
.log .text { overflow-wrap: anywhere; }
.log summary { cursor: pointer; }
.log pre { margin: 4px 0; overflow-x: auto; }

@media (max-width: 560px) {
  .logs input[type=search] { flex: 1 1 calc(100% - 60px); }
  .logs .filters > .button { order: -1; }
  .logs input[type=search] { order: -2; }
  .levels { width: 100%; }
  .levels button { flex: 1; padding: 6px 4px; }
  .time-range { flex: 1; }
  .time-range > button { flex: 1; justify-content: space-between; }
  .time-range .menu { right: auto; left: 0; }
  .log li, .log.by-level li { grid-template-columns: auto auto minmax(0, 1fr); padding: var(--space-2) var(--space-3); }
  .log .text { grid-column: 1 / -1; }
}
</style>
