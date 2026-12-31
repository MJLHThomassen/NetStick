// The pages for the first setup, and for a phone or computer that the stick doesn't know yet.
import { savePairing, saveSetup } from "./api.js";
import { banner } from "./cards.js";
import { h } from "./dom.js";
import { icon } from "./icons.js";
import { showRestart } from "./restart.js";
import { makeForm, networkFields, pairingFields, passwordField } from "./settings.js";

const CODE_HINT = "In the dashboard, open Sticks and choose Add stick to get a code. It works for 15 minutes.";

/** Show the form for the Wi-Fi and the server. */
export function showSetup(view, status) {
  const isPaired = status.name && status.state !== "removed";
  const network = networkFields(status.ssid);
  const password = passwordField();
  const pairing = pairingFields(status.server);
  const form = makeForm([
    h("section", { class: "card panel stack" }, h("h2", {}, icon("wifi", 24), "Wi-Fi"), network.fields, password.element),
    h("section", { class: "card panel stack" }, h("h2", {}, icon("server", 24), "Server"), pairing.fields,
      h("p", { class: "small" }, isPaired ? "This stick is already paired. Leave the code empty to keep it that way." : CODE_HINT)),
  ], async () => {
    await saveSetup({ ...pairing.getPairing(), ssid: network.getNetwork(), pass: password.input.value, keepPairing: Boolean(isPaired) });
    showRestart(view, status.hostname, [
      h("ol", {}, h("li", {}, `Connect your phone to your own Wi-Fi, ${network.getNetwork()}.`), h("li", {}, "Open the page of the stick to see if it worked.")),
      h("p", { class: "small" }, "Doesn't it open? Then look for the network of the stick again. The page there tells you what went wrong."),
    ]);
  });
  view.replaceChildren(h("div", { class: "setup stack" },
    status.wifiError ? banner("is-bad", status.wifiError) : h("p", {}, "Connect this stick to your Wi-Fi and your server."), form));
}

/** Show the form for a stick that has Wi-Fi, but no server yet. */
export function showPairing(view, status) {
  const pairing = pairingFields(status.server);
  view.replaceChildren(h("section", { class: "card panel setup stack" }, h("h2", {}, icon("server", 24), "Connect to your server"),
    h("p", { class: "small" }, CODE_HINT), makeForm(pairing.fields, () => savePairing(pairing.getPairing())),
    h("p", { class: "small" }, "You can also press the button on the stick to see its files without a server.")));
}

const STICK = `<svg width="300" height="130" viewBox="0 0 300 130" fill="none" stroke="currentColor" stroke-width="3" stroke-linejoin="round" aria-hidden="true"><rect x="16" y="42" width="58" height="46" fill="var(--soft)"/><path d="M32 54h12v8H32zM32 70h12v8H32z" stroke-width="2"/><rect x="74" y="26" width="206" height="78" fill="var(--surface)"/><rect x="98" y="44" width="96" height="42" fill="var(--soft)" stroke-width="2"/><circle cx="240" cy="65" r="24" fill="var(--accent-tint)" stroke="none"/><circle cx="240" cy="65" r="13" fill="var(--accent)" stroke="none"/></svg>`;

/** Ask the user to press the button on the stick. */
export function showLocked(view) {
  const section = h("section", { class: "card press stack" });
  section.innerHTML = STICK;
  section.append(h("h2", {}, "Press the button on the stick"),
    h("p", {}, "Then you can see and change the files here. You only do this once on each phone or computer."),
    h("p", { class: "small", role: "status" }, "Waiting for the button…"));
  view.replaceChildren(section);
}
