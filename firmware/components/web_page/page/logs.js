// The log of the firmware, newest first.
import { getLogs, getWholeLog } from "./api.js";
import { h, toast } from "./dom.js";
import { icon } from "./icons.js";

const MAX_LINES = 1000;

let lines = []; // newest first
let onlyProblems = false;
let status;
let list, searchBox, filters, page;

/** @returns For example "11:03:12", or the time since the start if the stick doesn't know the time yet */
function formatMoment({ at, uptime }) {
  if (at) return new Date(at * 1000).toLocaleTimeString(undefined, { hour: "2-digit", minute: "2-digit", second: "2-digit" });
  return `+${uptime} s`;
}

/** @returns The heading above a line: its day, or that it is from before the restart */
function getHeading({ at, before }) {
  const day = at && new Date(at * 1000).toLocaleDateString(undefined, { weekday: "long", day: "numeric", month: "long" });
  return [before && "Before the restart", day].filter(Boolean).join(", ") || "Just after the start";
}

const makeLine = (line) =>
  h("li", { class: { warning: "is-warn", error: "is-bad" }[line.level] || "" },
    h("time", { class: "small" }, formatMoment(line)),
    h("span", { class: "part small" }, line.part),
    h("div", { class: "text" }, line.level !== "info" && icon(line.level === "error" ? "cross" : "warning", 18), h("div", {}, line.text)));

function draw() {
  const search = searchBox.value.trim().toLowerCase();
  const shown = lines.filter((line) => (!onlyProblems || line.level !== "info") && `${line.part}: ${line.text}`.toLowerCase().includes(search));
  const groups = [];
  for (const line of shown) {
    const heading = getHeading(line);
    if (groups.at(-1)?.heading !== heading) groups.push({ heading, lines: [] });
    groups.at(-1).lines.push(line);
  }
  const empty = search ? "No lines with this text." : onlyProblems ? "No problems." : "Nothing happened yet.";
  list.replaceChildren(...groups.map((group) => h("section", {}, h("h2", {}, group.heading), h("ol", { class: "card log" }, group.lines.map(makeLine)))),
    ...(shown.length ? [] : [h("p", { class: "message" }, empty)]));
  for (const button of filters.children) button.setAttribute("aria-pressed", String((button.value === "problems") === onlyProblems));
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
  const filter = (value, label) => h("button", { type: "button", value, onclick: () => { onlyProblems = value === "problems"; draw(); } }, label);
  filters = h("div", { class: "filters", role: "group", "aria-label": "Which lines to show" }, filter("all", "All"), filter("problems", "Problems"));
  searchBox = h("input", { type: "search", placeholder: "Search", "aria-label": "Search the logs", oninput: draw });
  list = h("div", { class: "stack" });
  return h("div", { class: "logs stack" }, h("h1", {}, "Logs"),
    h("div", { class: "row tools" }, filters, searchBox,
      h("button", { type: "button", title: "Download the log", "aria-label": "Download the log", onclick: download }, icon("download"), h("span", {}, "Download"))),
    list, h("p", { class: "small" }, "The stick keeps the newest lines. They are gone when you unplug it."));
}

/** Show the log, and add new lines. */
export async function updateLogs(view, newStatus) {
  status = newStatus;
  const fresh = await getLogs(lines[0]?.id ?? 0);
  // After the stick was unplugged, the numbers start again. Then it sends all its lines.
  lines = [...fresh.reverse(), ...lines].slice(0, MAX_LINES);
  page ||= makePage();
  const isNew = !page.isConnected;
  if (isNew) view.replaceChildren(page);
  if (isNew || fresh.length) draw();
}
