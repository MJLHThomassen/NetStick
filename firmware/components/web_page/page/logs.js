// The log of the firmware, newest first.
import { getLogs, getWholeLog, openLogs } from "./api.js";
import { h, toast } from "./dom.js";
import { icon } from "./icons.js";
import { makeSorting, makeSortButtons } from "./sort.js";
import { makeTimeRange } from "./time-range.js";

const MAX_LINES = 1000;

const LEVELS = { info: "Info", warning: "Warning", error: "Error" };
const HEADINGS = { info: "Info", warning: "Warnings", error: "Errors" };

let lines = []; // newest first
let levels = Object.keys(LEVELS); // the severities that show
let status;
let socket = null; // gets new lines while the tab is open
let list, searchBox, levelButtons, timeRange, page;

const sorting = makeSorting("netstick-log-sort", {
  time: ["Time", "Oldest first", "Newest first"],
  level: ["Severity", "Info first", "Errors first"],
}, { name: "time", isUp: false });

/**
 * Get the time of a line. If the stick didn't know the time yet, it follows from how long ago the line was.
 * @returns The time in milliseconds, or null for a line from before a restart without a time
 */
function getTime({ at, uptime, before }) {
  if (at) return at * 1000;
  return before ? null : Date.now() - (status.uptime - uptime) * 1000;
}

/** Write the time of a line, with the date if the lines are not sorted by day. */
function formatMoment(time) {
  if (!time) return "No time";
  const date = new Date(time);
  const clock = date.toLocaleTimeString(undefined, { hour: "2-digit", minute: "2-digit", second: "2-digit", hourCycle: "h23" });
  return sorting.field === "level" ? `${date.toLocaleDateString(undefined, { day: "numeric", month: "short" })}, ${clock}` : clock;
}

/** @returns The heading above a line: its severity, or its day and if it is from before the restart */
function getHeading({ level, before, time }) {
  if (sorting.field === "level") return HEADINGS[level];
  const day = time && new Date(time).toLocaleDateString(undefined, { weekday: "long", day: "numeric", month: "long" });
  return [before && "Before the restart", day].filter(Boolean).join(", ");
}

const makeLine = ({ level, part, text, time }) =>
  h("li", { class: { warning: "is-warn", error: "is-bad" }[level] || "" },
    h("time", { class: "small" }, formatMoment(time)),
    h("span", { class: "level small" }, level !== "info" && icon(level === "error" ? "cross" : "warning", 16), LEVELS[level]),
    h("span", { class: "part small" }, part),
    h("div", { class: "text" }, text));

/** Put the lines in the chosen order. The clock of the stick can jump, so the order in time is the order of the lines. */
function sortLines(items) {
  if (sorting.field === "time") return sorting.isUp ? items.reverse() : items;
  const order = Object.keys(LEVELS);
  return items.sort((a, b) => (order.indexOf(a.level) - order.indexOf(b.level)) * (sorting.isUp ? 1 : -1));
}

function draw() {
  const search = searchBox.value.trim().toLowerCase();
  const { from, to } = timeRange.getLimits();
  const found = lines
    .map((line) => ({ ...line, time: getTime(line) }))
    .filter((line) => levels.includes(line.level) && `${line.part}: ${line.text}`.toLowerCase().includes(search));
  const hasTime = (line) => !(from || to) || line.time;
  const shown = sortLines(found.filter((line) => hasTime(line) && (!from || line.time >= from) && (!to || line.time <= to)));
  const hidden = found.filter((line) => !hasTime(line)).length;
  const groups = [];
  for (const line of shown) {
    const heading = getHeading(line);
    if (groups.at(-1)?.heading !== heading) groups.push({ heading, lines: [] });
    groups.at(-1).lines.push(line);
  }
  const isFiltered = search || from || to || levels.length < 3;
  const empty = !levels.length ? "Turn on Info, Warning or Error to see lines." : isFiltered ? "No lines fit your choices." : "Nothing happened yet.";
  const order = sorting.field === "level" ? " by-level" : "";
  list.replaceChildren(...groups.map((group) => h("section", {}, h("h2", {}, group.heading), h("ol", { class: "card log" + order }, group.lines.map(makeLine)))),
    shown.length ? "" : h("p", { class: "message" }, empty),
    hidden ? h("p", { class: "small" }, `${hidden} ${hidden === 1 ? "line" : "lines"} without a time ${hidden === 1 ? "is" : "are"} hidden.`) : "");
}

/** Draw the buttons for the severities. */
function drawLevels() {
  levelButtons.replaceChildren(...Object.entries(LEVELS).map(([level, label]) => {
    const isOn = levels.includes(level);
    return h("button", { type: "button", "aria-pressed": String(isOn), onclick: () => toggleLevel(level) }, isOn && icon("save", 16), label);
  }));
}

/** Show or hide the lines with a severity. */
function toggleLevel(level) {
  levels = levels.includes(level) ? levels.filter((one) => one !== level) : [...levels, level];
  drawLevels();
  levelButtons.children[Object.keys(LEVELS).indexOf(level)].focus();
  draw();
}

/** @returns For example "2027-01-02 14:28:05" */
const formatDate = (date) => date.toLocaleString("sv");

/** Save the lines and the whole log as a text file, like "netstick-log-sewing-room-2027-01-02-1428.txt". */
async function download() {
  const now = new Date();
  const start = new Date(now - status.uptime * 1000);
  try {
    const whole = await getWholeLog();
    const text = [
      `NetStick ${status.firmware}, ${status.board}, ${formatDate(now)}`, "",
      "The last things that happened:",
      ...[...lines].reverse().map((line) => `${line.at ? formatDate(new Date(line.at * 1000)) : `+${line.uptime} s`} ${line.level} ${line.part}: ${line.text}`), "",
      `Everything since the stick started, around ${formatDate(start)}. The number between ( ) is the time since then in milliseconds:`,
      whole,
    ].join("\n");
    const url = URL.createObjectURL(new Blob([text], { type: "text/plain" }));
    const date = formatDate(now).slice(0, 16).replace(" ", "-").replace(":", "");
    h("a", { href: url, download: `netstick-log-${status.hostname}-${date}.txt` }).click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  } catch (error) {
    toast(error.message);
  }
}

function makePage() {
  levelButtons = h("div", { class: "filters", role: "group", "aria-label": "Which lines to show" });
  searchBox = h("input", { type: "search", placeholder: "Search", "aria-label": "Search the logs", oninput: draw });
  timeRange = makeTimeRange(draw);
  list = h("div", { class: "stack" });
  drawLevels();
  return h("div", { class: "logs stack" }, h("h1", {}, "Logs"),
    h("div", { class: "row tools" }, searchBox, levelButtons,
      timeRange.area, makeSortButtons(draw, sorting),
      h("button", { type: "button", class: "download", title: "Download the log", "aria-label": "Download the log", onclick: download }, icon("download"))),
    list, h("p", { class: "small" }, "The stick keeps the newest lines. They are gone when you unplug it."));
}

/** Add lines that the page doesn't have yet. */
function addLines(fresh) {
  if (!fresh.length) return;
  lines = [...fresh.reverse(), ...lines].slice(0, MAX_LINES);
  draw();
}

/** Stop getting new lines. */
export function closeLogs() {
  socket?.close();
  socket = null;
}

/** Get new lines as soon as they are there. If this stops, the page asks for them at the next refresh. */
function listen() {
  closeLogs();
  const own = (socket = openLogs(lines[0]?.id ?? 0, (line) => { if (own === socket) addLines([line]); }));
  own.onclose = () => { if (own === socket) socket = null; };
}

/** Show the log, and add new lines. */
export async function updateLogs(view, newStatus) {
  if (newStatus.uptime < status?.uptime) closeLogs(); // the stick restarted
  status = newStatus;
  page ||= makePage();
  if (socket?.readyState !== WebSocket.OPEN) {
    // After the stick was unplugged, the numbers start again. Then it sends all its lines.
    const before = lines;
    const fresh = await getLogs(lines[0]?.id ?? 0);
    if (lines === before) addLines(fresh); // or a click started this function twice
    listen();
  }
  if (!page.isConnected) {
    view.replaceChildren(page);
    draw();
  }
}
