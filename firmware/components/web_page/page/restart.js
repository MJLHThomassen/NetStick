// The page after a change that restarts the stick.
import { h } from "./dom.js";

let restarting = false;

/** @returns true if the stick restarts, so that it doesn't answer now */
export const isRestarting = () => restarting;

/**
 * Show how to open the page again.
 * @param hostname The name of the stick after the restart
 * @param content What the user has to know
 * @param end The part of the address after the name
 */
export function showRestart(view, hostname, content, end = "") {
  restarting = true;
  view.replaceChildren(h("section", { class: "card panel setup stack" },
    h("h2", {}, "Saved. The stick restarts now."), content,
    h("a", { class: "button main", href: `http://${hostname}.local/${end}` }, hostname + ".local"),
    h("p", { class: "small" }, "Wait about 10 seconds before you open it.")));
}
