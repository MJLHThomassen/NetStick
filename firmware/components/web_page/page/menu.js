// The menu in the top bar on a phone, with the tabs, the version, and light or dark mode.
import { icon } from "./icons.js";

const header = document.querySelector("header");
const button = document.getElementById("menu-button");

/** Open or close the menu. */
function show(isOpen) {
  header.classList.toggle("menu-open", isOpen);
  button.setAttribute("aria-expanded", String(isOpen));
  button.replaceChildren(icon(isOpen ? "cancel" : "menu", 24));
}

const isOpen = () => header.classList.contains("menu-open");

button.onclick = () => show(!isOpen());
header.addEventListener("click", (event) => { if (event.target.closest("a")) show(false); });
header.addEventListener("keydown", (event) => {
  if (event.key !== "Escape" || !isOpen()) return;
  show(false);
  button.focus();
});
document.addEventListener("pointerdown", (event) => { if (isOpen() && !header.contains(event.target)) show(false); });
show(false);
