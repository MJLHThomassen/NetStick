// The settings of the small screen on the stick.
import { saveScreen } from "./api.js";
import { field, h, toast } from "./dom.js";

const DIRECTIONS = [[0, "Wide"], [180, "Wide, turned around"], [90, "Upright"], [270, "Upright, turned around"]];
const TIMES = [3, 5, 10, 20, 30];
// web_page_screen.c uses the same names.
const PAGES = [
  ["links", "Connections"], ["wifi", "Wi-Fi"], ["server", "Server"], ["space", "Free space"],
  ["file", "Newest file"], ["open", "QR code for this page"], ["name", "Name of the stick"],
];

const makeList = (options, value, onchange) => {
  const list = h("select", { onchange }, options.map(([key, text]) => new Option(text, key)));
  list.value = value;
  return list;
};

/** @returns The fields for the screen. Every change is saved right away. */
export function makeScreenFields(screen) {
  const save = async () => {
    screen.turn = Number(direction.value);
    screen.seconds = Number(time.value);
    screen.hidden = PAGES.map(([name]) => name).filter((name, i) => !boxes[i].checked);
    try {
      await saveScreen(screen);
    } catch (error) {
      toast(error instanceof TypeError ? "The stick doesn't answer." : error.message);
    }
  };
  const direction = makeList(DIRECTIONS, screen.turn, save);
  const time = makeList(TIMES.map((seconds) => [seconds, seconds + " seconds"]), screen.seconds, save);
  const boxes = PAGES.map(([name]) => {
    const box = h("input", { type: "checkbox", onchange: save });
    box.checked = !screen.hidden.includes(name);
    return box;
  });
  return h("div", { class: "stack" },
    field("Direction", direction),
    field("Time for each page", time),
    h("fieldset", {}, h("legend", {}, "Pages"), PAGES.map(([, text], i) => h("label", { class: "check" }, boxes[i], text))),
    h("p", { class: "small" }, "The screen always shows messages, for example when something goes wrong."));
}
