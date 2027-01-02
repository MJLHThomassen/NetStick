// The menu for light or dark mode, at the top right.
import { h, iconButton } from "./dom.js";
import { icon } from "./icons.js";

const KEY = "netstick-theme"; // index.html uses it too
const CHOICES = [["", "Same as device", "device"], ["light", "Light", "sun"], ["dark", "Dark", "moon"]];

const area = document.getElementById("theme");
const root = document.documentElement;
let isOpen = false;

function choose(theme) {
  root.style.colorScheme = theme;
  try {
    if (theme) localStorage.setItem(KEY, theme);
    else localStorage.removeItem(KEY);
  } catch {}
  close();
}

/** Close the menu, and go back to the button. On a phone there is no button, and the choices always show. */
function close() {
  isOpen = false;
  draw();
  area.querySelector("button").focus();
  if (document.activeElement === document.body) area.querySelector("[aria-pressed=true]").focus();
}

function toggle() {
  if (isOpen) return close();
  isOpen = true;
  draw();
  area.querySelector(".menu button").focus();
}

function draw() {
  const chosen = CHOICES.find(([theme]) => theme === root.style.colorScheme) || CHOICES[0];
  const button = iconButton(chosen[2], "Light or dark mode", toggle);
  button.setAttribute("aria-expanded", String(isOpen));
  area.classList.toggle("theme-open", isOpen);
  area.replaceChildren(button);
  area.append(h("div", { class: "menu", role: "group", "aria-label": "Light or dark mode" }, CHOICES.map((choice) =>
    h("button", { type: "button", "aria-pressed": String(choice === chosen), onclick: () => choose(choice[0]) },
      icon(choice[2]), h("span", {}, choice[1]), choice === chosen && icon("save")))));
}

area.onkeydown = (event) => { if (event.key === "Escape" && isOpen) close(); };
document.addEventListener("pointerdown", (event) => {
  if (!isOpen || area.contains(event.target)) return;
  isOpen = false;
  draw();
});
draw();
