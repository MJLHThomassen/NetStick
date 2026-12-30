// The pages for the first setup, and for a phone or computer that the stick doesn't know yet.
import { savePairing, saveSetup } from "./api.js";
import { h } from "./dom.js";
import { makeForm, networkFields, pairingFields, passwordField } from "./settings.js";

const CODE_HINT = "In the dashboard, open Sticks and choose Add stick to get a code. It works for 15 minutes.";
let saved = false;

/** @returns true after the setup is saved, because the stick restarts then */
export const isSaved = () => saved;

/** Show what to do after the setup is saved. */
function showSaved(view, status, network) {
  const address = `http://${status.hostname}.local`;
  view.replaceChildren(h("section", { class: "card panel setup stack" },
    h("h2", {}, "Saved. The stick restarts now."),
    h("ol", {}, h("li", {}, `Connect your phone to your own Wi-Fi, ${network}.`), h("li", {}, "Open the page of the stick to see if it worked.")),
    h("a", { class: "button main", href: address }, `${status.hostname}.local`),
    h("p", { class: "small" }, "Doesn't it open? Then look for the network of the stick again. The page there tells you what went wrong.")));
}

/** Show the form for the Wi-Fi and the server. */
export function showSetup(view, status) {
  const isPaired = status.name && status.state !== "removed";
  const network = networkFields(status.ssid);
  const password = passwordField();
  const pairing = pairingFields(status.server);
  const form = makeForm([
    h("section", { class: "card panel stack" }, h("h2", {}, "Wi-Fi"), network.fields, password.element),
    h("section", { class: "card panel stack" }, h("h2", {}, "Server"), pairing.fields,
      h("p", { class: "small" }, isPaired ? "This stick is already paired. Leave the code empty to keep it that way." : CODE_HINT)),
  ], async () => {
    await saveSetup({ ...pairing.getPairing(), ssid: network.getNetwork(), pass: password.input.value, keepPairing: Boolean(isPaired) });
    saved = true;
    showSaved(view, status, network.getNetwork());
  });
  view.replaceChildren(h("div", { class: "setup stack" },
    status.wifiError ? h("p", { class: "banner warn" }, status.wifiError) : h("p", {}, "Connect this stick to your Wi-Fi and your server."), form));
}

/** Show the form for a stick that has Wi-Fi, but no server yet. */
export function showPairing(view, status) {
  const pairing = pairingFields(status.server);
  view.replaceChildren(h("section", { class: "card panel setup stack" }, h("h2", {}, "Connect to your server"),
    h("p", { class: "small" }, CODE_HINT), makeForm(pairing.fields, () => savePairing(pairing.getPairing()))));
}

const STICK = `<svg width="300" height="130" viewBox="0 0 300 130" fill="none" stroke="currentColor" stroke-width="3" stroke-linejoin="round" aria-hidden="true"><rect x="16" y="42" width="58" height="46" rx="3" fill="var(--soft)"/><path d="M32 54h12v8H32zM32 70h12v8H32z" stroke-width="2"/><rect x="74" y="26" width="206" height="78" rx="12" fill="var(--surface)"/><rect x="98" y="44" width="96" height="42" rx="4" fill="var(--soft)" stroke-width="2"/><circle cx="240" cy="65" r="24" fill="var(--selected)" stroke="none"/><circle cx="240" cy="65" r="13" fill="var(--accent)" stroke="none"/></svg>`;

/** Ask the user to press the button on the stick. */
export function showLocked(view) {
  const section = h("section", { class: "card press stack" });
  section.innerHTML = STICK;
  section.append(h("h2", {}, "Press the button on the stick"),
    h("p", {}, "Then you can see and change the files here. You only do this once on each phone or computer."),
    h("p", { class: "small", role: "status" }, "Waiting for the button…"));
  view.replaceChildren(section);
}
