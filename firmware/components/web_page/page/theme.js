// The button for light or dark mode. Without a choice, the page looks like the rest of the computer or phone.
import { icon } from "./icons.js";

const KEY = "netstick-theme"; // index.html uses it too
const button = document.getElementById("theme");
const root = document.documentElement;
const system = matchMedia("(prefers-color-scheme: dark)");

const isDark = () => (root.style.colorScheme ? root.style.colorScheme === "dark" : system.matches);

function draw() {
  const label = `Switch to ${isDark() ? "light" : "dark"} mode`;
  button.replaceChildren(icon(isDark() ? "sun" : "moon"));
  button.title = label;
  button.setAttribute("aria-label", label);
}

button.onclick = () => {
  const theme = isDark() ? "light" : "dark";
  root.style.colorScheme = theme;
  try { localStorage.setItem(KEY, theme); } catch {}
  draw();
};
system.onchange = draw;
draw();
