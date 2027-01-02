// The menu to choose a time range for the log.
import { field, h } from "./dom.js";
import { icon } from "./icons.js";

const HOUR = 3600_000;
const NAMES = { any: "Any time", hour: "Last hour", today: "Today", week: "Last 7 days" };

/**
 * Make the button with the menu.
 * @param onchange Called when the range changes
 * @returns The element, and a function that gets the limits in milliseconds. A limit of 0 is no limit
 */
export function makeTimeRange(onchange) {
  const area = h("div", { class: "sort time-range" });
  let name = "any"; // or "own"
  let isOpen = false;

  const makeBox = () => h("input", { type: "datetime-local", onchange: () => {
    name = fromBox.value || toBox.value ? "own" : "any";
    draw();
    onchange();
  } });
  const [fromBox, toBox] = [makeBox(), makeBox()];

  const show = (open) => {
    isOpen = open;
    draw();
    area.querySelector(open ? ".menu button" : "button").focus();
  };
  const choose = (next) => {
    name = next;
    fromBox.value = toBox.value = "";
    show(false);
    onchange();
  };
  const choice = ([key, label]) =>
    h("button", { type: "button", "aria-pressed": String(key === name), onclick: () => choose(key) }, label, key === name && h("span", {}, icon("save")));
  const menu = h("div", { class: "menu", role: "group", "aria-label": "Time" });

  /** Draw the button and the choices. The fields stay, because somebody can be typing in them. */
  const draw = () => {
    const label = NAMES[name] || "Own times";
    const button = h("button", { type: "button", class: name === "any" ? "" : "active", title: "Choose the time", "aria-label": "Time: " + label, "aria-expanded": String(isOpen), onclick: () => show(!isOpen) }, label, icon("down", 16));
    if (area.firstChild) area.firstChild.replaceWith(button);
    else area.append(button, menu);
    menu.hidden = !isOpen;
    const choices = h("div", {}, Object.entries(NAMES).map(choice));
    if (menu.firstChild) menu.firstChild.replaceWith(choices);
    else menu.append(choices, field("From", fromBox), field("To", toBox));
  };

  area.onkeydown = (event) => { if (event.key === "Escape" && isOpen) show(false); };
  document.addEventListener("pointerdown", (event) => {
    if (!isOpen || area.contains(event.target)) return;
    isOpen = false;
    draw();
  });
  draw();

  const getLimits = () => ({
    from: { hour: Date.now() - HOUR, today: new Date().setHours(0, 0, 0, 0), week: Date.now() - 7 * 24 * HOUR }[name] || (fromBox.value && new Date(fromBox.value).getTime()) || 0,
    to: toBox.value ? new Date(toBox.value).getTime() + 59_999 : 0, // the whole last minute
  });
  return { area, getLimits };
}
