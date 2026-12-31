// The settings of the small screen on the stick.
import { saveScreen } from "./api.js";
import { field, h, toast } from "./dom.js";
import { icon } from "./icons.js";
import { makePreview } from "./screen-preview.js";

// Degrees, the name, and where the USB plug is then.
const DIRECTIONS = [[0, "Wide", "right"], [180, "Wide", "left"], [90, "Upright", "top"], [270, "Upright", "bottom"]];
const TIMES = [3, 5, 10, 20, 30];
// web_page_screen.c uses the same names.
const PAGES = [
  ["links", "Connections"], ["wifi", "Wi-Fi"], ["server", "Server"], ["space", "Free space"],
  ["file", "Newest file"], ["open", "QR code for this page"], ["name", "Name of the stick"],
];

/** @returns A drawing of the stick. The text on its screen is always upright. */
function drawStick(turn) {
  const isUpright = turn % 180 !== 0;
  const box = document.createElement("div");
  box.innerHTML = `<svg viewBox="0 0 72 72" width="72" height="72" fill="none" stroke="currentColor" stroke-width="2" aria-hidden="true">
<g transform="rotate(${-turn} 36 36)"><path d="M3 19h52v34H3zM55 26h14v20H55M62 32h3M62 40h3"/></g>
<g transform="${isUpright ? `translate(24 ${turn === 90 ? 22 : 8})` : `translate(${turn === 0 ? 8 : 22} 24)`}">
<path fill="currentColor" stroke="none" d="${isUpright ? "M0 0h24v42H0z" : "M0 0h42v24H0z"}"/>
<path stroke="var(--surface)" stroke-width="3" d="${isUpright ? "M5 11h14M5 20h14M5 29h8" : "M6 8h30M6 16h18"}"/></g></svg>`;
  return box.firstChild;
}

const directionButton = ([turn, name, plug], isChosen, onchange) => h("label", { class: "direction" },
  h("input", { type: "radio", name: "direction", value: turn, checked: isChosen, onchange }),
  h("span", {}, drawStick(turn), h("strong", {}, name), h("span", { class: "small" }, "Plug " + plug)));

/** @returns The settings of the screen and a preview. Every change is saved right away. */
export function makeScreenPanel(screen) {
  const save = async () => {
    try {
      await saveScreen(screen);
    } catch (error) {
      toast(error instanceof TypeError ? "The stick doesn't answer." : error.message);
    }
  };
  const getPages = () => PAGES.filter(([name]) => !screen.hidden.includes(name));
  const preview = makePreview(screen, getPages);

  const time = h("select", { onchange: () => { screen.seconds = Number(time.value); preview.update(); save(); } },
    TIMES.map((seconds) => new Option(seconds + " seconds", seconds)));
  time.value = screen.seconds;

  const turnTo = (turn) => { screen.turn = turn; preview.update(); save(); };
  const showPage = (name, isShown) => {
    screen.hidden = screen.hidden.filter((hidden) => hidden !== name).concat(isShown ? [] : name);
    preview.update(isShown && name);
    save();
  };

  return h("section", { class: "card panel stack screen" }, h("h2", {}, icon("screen", 24), "Screen"),
    h("div", { class: "screen-columns" },
      h("div", { class: "stack" },
        h("fieldset", { class: "directions" }, h("legend", {}, "Direction"),
          DIRECTIONS.map((direction) => directionButton(direction, direction[0] === screen.turn, () => turnTo(direction[0])))),
        field("Time for each page", time),
        h("fieldset", { class: "pages" }, h("legend", {}, "Pages"), PAGES.map(([name, text]) => h("label", { class: "check" },
          h("input", { type: "checkbox", checked: !screen.hidden.includes(name), onchange: (event) => showPage(name, event.target.checked) }), text))),
        h("p", { class: "small" }, "The screen always shows messages, for example when something goes wrong.")),
      preview.element));
}
