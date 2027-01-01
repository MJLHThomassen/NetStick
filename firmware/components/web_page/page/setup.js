// The pages for the first setup, and for a phone or computer that the stick doesn't know yet.
import { savePairing, saveSetup } from "./api.js";
import { banner } from "./cards.js";
import { field, h } from "./dom.js";
import { icon } from "./icons.js";
import { showRestart } from "./restart.js";
import { makeForm, networkFields, pairingFields, passwordField } from "./settings.js";

const CODE_HINT = "In the dashboard, open Sticks and choose Add stick to get a code. It works for 15 minutes.";

/** @returns true if the stick has a server that it can keep */
const isPaired = (status) => Boolean(status.server) && !status.newServer && !["alone", "not_paired", "removed"].includes(status.state);

/**
 * Make the choice between a stick with and without a server.
 * @returns The fields, and a function to get what the user chose
 */
function useFields(status) {
  const pairing = pairingFields(status.server);
  const name = h("input", { maxlength: 32, value: status.name, placeholder: "For example Sewing room", autocomplete: "off" });
  const parts = {
    alone: field("Name of the stick", name),
    server: h("div", { class: "stack" }, pairing.fields, h("p", { class: "small" }, isPaired(status) ? "This stick is already paired. Leave the code empty to keep it that way." : CODE_HINT)),
  };
  let use;
  const show = (value) => {
    use = value;
    for (const [part, element] of Object.entries(parts)) element.hidden = part !== use;
  };
  const start = status.server ? "server" : "alone";
  const choice = (value, title, text) => h("label", { class: "choice" },
    h("input", { type: "radio", name: "use", checked: value === start, onchange: () => show(value) }),
    h("span", {}, h("strong", {}, title), h("span", { class: "small" }, text)));
  show(start);
  return {
    fields: [
      h("div", { class: "choices", role: "radiogroup", "aria-label": "How do you want to use the stick?" },
        choice("alone", "Without a server", "You put files on the stick with its own page. You can connect to a server later."),
        choice("server", "With a server", "Your NetStick server sends the files to the stick.")),
      parts.alone, parts.server],
    getUse: () => {
      if (use === "alone") return { use, name: name.value.trim() };
      const keeps = isPaired(status) && !pairing.getPairing().code;
      return keeps ? {} : { use, ...pairing.getPairing() };
    },
  };
}

/** Show the server that the stick connects to after this, with a button to choose something else. */
function flashedFields(server, onChange) {
  return h("div", { class: "flashed" }, h("div", {}, h("span", { class: "address" }, server.startsWith("https://") && icon("lock", 16), server),
    h("span", { class: "small" }, "The stick connects to your server by itself. You don't need a code.")),
  h("button", { type: "button", onclick: onChange }, "Change"));
}

/** Show the form for the first setup, or for a stick that can't connect to its Wi-Fi. */
export function showSetup(view, status) {
  const network = networkFields(status.ssid);
  const password = passwordField();
  const use = useFields(status);
  const choices = h("section", { class: "card panel stack" }, h("h2", {}, icon("usb", 24), "How do you want to use the stick?"), use.fields);
  const flashed = status.newServer && h("section", { class: "card panel stack" }, h("h2", {}, icon("server", 24), "Your server"), flashedFields(status.newServer, () => flashed.replaceWith(choices)));
  const form = makeForm([
    h("section", { class: "card panel stack" }, h("h2", {}, icon("wifi", 24), "Wi-Fi"), network.fields, password.element),
    flashed || choices,
  ], async () => {
    await saveSetup({ ...(flashed && flashed.isConnected ? {} : use.getUse()), ssid: network.getNetwork(), pass: password.input.value });
    showRestart(view, status.hostname, [
      h("ol", {}, h("li", {}, `Connect your phone to your own Wi-Fi, ${network.getNetwork()}.`), h("li", {}, "Open the page of the stick to see if it worked.")),
      h("p", { class: "small" }, "Doesn't it open? Then look for the network of the stick again. The page there tells you what went wrong."),
    ]);
  });
  view.replaceChildren(h("div", { class: "setup stack" },
    status.wifiError ? banner("is-bad", status.wifiError) : h("p", {}, "Connect this stick to your Wi-Fi."), form));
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
