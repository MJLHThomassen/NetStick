// The page with what is new in every version of the firmware.
import { getChangelog } from "./api.js";
import { makeVersionCard } from "./cards.js";
import { h } from "./dom.js";
import { makeUpdateCard } from "./firmware.js";

let versions; // as { version, changes }, newest first
const update = h("div", { hidden: true }); // the new firmware

/** @returns The versions and their changes, from the text of a changelog */
const parseChangelog = (text) => text.split(/^## /m).slice(1).map((part) => {
  const [version, ...lines] = part.split("\n");
  return { version: version.trim(), changes: lines.filter((line) => line.startsWith("- ")).map((line) => line.slice(2)) };
});

/** Show new firmware that is not on the stick yet. It is only drawn again if it changed. */
function drawUpdate(status) {
  const card = makeUpdateCard(status, () => drawUpdate(status));
  update.hidden = !card;
  if (update.innerHTML !== (card?.outerHTML ?? "")) update.replaceChildren(...(card ? [card] : []));
}

/** Show what is new. */
export async function updateChangelog(view, status) {
  versions ||= parseChangelog(await getChangelog());
  drawUpdate(status);
  if (update.isConnected) return;
  view.replaceChildren(h("div", { class: "changelog stack" }, h("h1", {}, "What's new"), update,
    versions.map(({ version, changes }) => makeVersionCard(version, version === status.firmware && "Your version", changes))));
}
