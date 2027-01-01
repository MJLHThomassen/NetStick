// The page with the settings of the stick.
import { getKeyLink, getNetworks, reconnectDrive, saveHostname, saveName, savePairing, saveSetup, syncNow } from "./api.js";
import { disconnect, isAlone, makeConnection, makeServerLink, makeServerState } from "./cards.js";
import { field, formatSignal, formatTime, h, toast } from "./dom.js";
import { icon } from "./icons.js";
import { showRestart } from "./restart.js";
import { makeScreenPanel } from "./screen.js";

const OTHER = "\n";
let status;
let open = ""; // the form that is open: "wifi", "server", "disconnect", "name" or "hostname"

const row = (name, value, ...more) => h("div", {}, h("dt", {}, name), h("dd", {}, value), more);
const button = (text, onclick) => h("button", { type: "button", onclick }, text);
const panel = (name, title, rows, form) => h("section", { class: "card panel stack" }, h("h2", {}, icon(name, 24), title), h("dl", {}, rows), form);

/**
 * Make a list with the Wi-Fi networks that the stick can see.
 * @returns The fields, and a function to get the chosen network
 */
export function networkFields(current = "") {
  const select = h("select", {}, h("option", { value: "" }, "Searching…"));
  const name = h("input", { maxlength: 32, autocapitalize: "none", spellcheck: "false" });
  const other = field("Network name", name);
  const show = () => { other.hidden = select.value !== OTHER; };
  const search = async () => {
    const networks = await getNetworks().catch(() => []);
    select.replaceChildren(...networks.map((network) => new Option(network.ssid + (network.open ? " (no password)" : ""), network.ssid)), new Option("Other network…", OTHER));
    if (networks.some((network) => network.ssid === current)) select.value = current;
    show();
  };
  select.onchange = show;
  other.hidden = true;
  search();
  return { fields: [field("Network", select), other], getNetwork: () => (select.value === OTHER ? name.value : select.value) };
}

/** @returns A password field with a button to show the password */
export function passwordField() {
  const input = h("input", { id: "wifi-password", type: "password", maxlength: 64, autocomplete: "off" });
  const toggle = button("Show", () => {
    input.type = input.type === "password" ? "text" : "password";
    toggle.textContent = input.type === "password" ? "Show" : "Hide";
  });
  const line = h("div", { class: "row" }, input, toggle);
  line.style.flexWrap = "nowrap";
  return { input, element: h("div", { class: "field" }, h("label", { for: "wifi-password" }, "Password"), line) };
}

/** @returns The fields for the server address and the pairing code */
export function pairingFields(server) {
  const address = h("input", { inputmode: "url", placeholder: "netstick.example.com or 192.168.1.10:7842", value: server, autocapitalize: "none", spellcheck: "false" });
  const code = h("input", { maxlength: 20, placeholder: "ABCD-EFGH-JKMN", autocomplete: "off", autocapitalize: "characters", spellcheck: "false" });
  return { fields: [field("Server address", address), field("Pairing code", code)], getPairing: () => ({ server: address.value, code: code.value.trim() }) };
}

/** @returns A form that shows what went wrong if saving fails */
export function makeForm(fields, save, ...buttons) {
  const problem = h("p", { class: "error", role: "alert" });
  const submit = h("button", { class: "main" }, "Save");
  return h("form", {
    class: "stack", autocomplete: "off",
    onsubmit: async (event) => {
      event.preventDefault();
      problem.textContent = "";
      submit.disabled = true;
      try {
        await save();
      } catch (error) {
        problem.textContent = error instanceof TypeError ? "The stick doesn't answer." : error.message;
      }
      submit.disabled = false;
    },
  }, fields, problem, h("div", { class: "row" }, submit, buttons));
}

const cancel = () => button("Cancel", () => { open = ""; draw(); });

function wifiForm() {
  const network = networkFields();
  const password = passwordField();
  return makeForm([network.fields, password.element, h("p", { class: "small" }, `If this doesn't work, the stick opens its own network, ${status.setupName}, so you can try again.`)], async () => {
    await saveSetup({ ssid: network.getNetwork(), pass: password.input.value });
    open = "";
    draw();
    toast("Saved. The stick restarts and connects to the new network.");
  }, cancel());
}

function serverForm() {
  const pairing = pairingFields(status.server);
  return makeForm([pairing.fields, h("p", { class: "small" }, "In the dashboard, open Sticks to get a code. It works for 15 minutes.")], async () => {
    await savePairing(pairing.getPairing());
    open = "";
    draw();
    toast("Saved. The stick pairs with the server.");
  }, cancel());
}

function hostnameForm() {
  const input = h("input", { maxlength: 32, value: status.hostname, placeholder: status.setupName.toLowerCase(), autocapitalize: "none", autocomplete: "off", spellcheck: "false" });
  return makeForm([field("Name in the address", input),
    h("p", { class: "small" }, `Use letters, numbers and dashes. Leave it empty for ${status.setupName.toLowerCase()}. The stick restarts after this.`)], async () => {
    const hostname = input.value.trim().toLowerCase();
    await saveHostname(hostname);
    open = "";
    showRestart(page.parentElement, hostname || status.setupName.toLowerCase(), h("p", {}, "The page of the stick has a new address. Save it if you use a bookmark."), getKeyLink());
  }, cancel());
}

function nameForm() {
  const input = h("input", { maxlength: 32, value: status.name, placeholder: "For example Sewing room", autocomplete: "off" });
  return makeForm(field("Name of the stick", input), async () => {
    await saveName(input.value.trim());
    open = "";
    toast("Saved.");
  }, cancel());
}

function disconnectForm() {
  const done = () => { open = ""; draw(); return disconnect(); };
  return h("div", { class: "stack" }, h("strong", {}, "Disconnect from this server?"),
    h("ul", {}, h("li", {}, "All files stay on the stick. You can change them on this page."),
      h("li", {}, 'The dashboard keeps this stick as "Disconnected", with its choice of files.'),
      h("li", {}, "If you pair it again there, files that are still the same are synced again.")),
    h("div", { class: "row" }, h("button", { type: "button", class: "main", onclick: done }, "Disconnect"), cancel()));
}

const toggle = (name) => () => { open = open === name ? "" : name; draw(); };

/** Ask the stick to do something, and show a message about it. */
const ask = (action, text) => async () => {
  try {
    await action();
    toast(text);
  } catch (error) {
    toast(error instanceof TypeError ? "The stick doesn't answer." : error.message);
  }
};

const page = h("div", { class: "settings" });
let screenPanel; // made once, so a change in another form doesn't restart the preview
const values = {}; // texts that change while the page is open

function serverPanel() {
  const form = open === "server" ? serverForm() : open === "disconnect" && disconnectForm();
  if (isAlone(status)) return panel("server", "Server", row("State", "No Server Connected", button("Connect", toggle("server"))), form);
  return panel("server", "Server", [
    row("Address", status.server ? makeServerLink(status.server) : "None", button("Change", toggle("server"))),
    !["pairing", "not_paired"].includes(status.state) && row("Connection", [makeConnection(status), !status.encrypted && h("div", { class: "small" }, "Others on the network can read your files. Use an https address if your server has one.")]),
    row("State", values.state, button("Disconnect", toggle("disconnect"))),
    row("Last synced", values.synced, button("Sync now", ask(syncNow, "The stick asks the server for changes."))),
  ], form);
}

function draw() {
  for (const name of ["state", "synced", "machine", "uptime", "signal"]) values[name] = h("span");
  page.replaceChildren(
    h("div", { class: "stack" },
      panel("wifi", "Wi-Fi", [row("Network", status.ssid, button("Change", toggle("wifi"))), row("Signal", values.signal)], open === "wifi" && wifiForm()),
      serverPanel()),
    panel("usb", "This stick", [
      row("Name", status.name || "None", isAlone(status) && button("Change", toggle("name"))),
      row("Address", [status.hostname + ".local", h("br"), status.ip], button("Change", toggle("hostname"))),
      row("Drive", status.storage),
      row("USB Host", values.machine, button("Reconnect", ask(reconnectDrive, "The machine reads the drive again."))),
      row("Board", status.board),
      row("On for", values.uptime),
    ], open === "name" ? nameForm() : open === "hostname" && hostnameForm()),
    status.screen && (screenPanel ||= makeScreenPanel(status.screen)));
  fillValues();
}

function fillValues() {
  values.state.replaceChildren(makeServerState(status));
  values.synced.textContent = status.synced < 0 ? "Not since the stick started" : status.synced < 60 ? "Just now" : formatTime(status.synced) + " ago";
  values.machine.textContent = !status.machine ? "Not connected" : status.driveInUse ? "Using the drive" : "Connected";
  values.uptime.textContent = formatTime(status.uptime);
  values.signal.textContent = formatSignal(status.rssi);
}

/** Show the settings. An open form is kept. */
export function updateSettings(view, newStatus) {
  const before = status;
  status = newStatus;
  const changed = !before || ["server", "ssid", "name", "ip", "hostname"].some((key) => before[key] !== status[key]) || isAlone(before) !== isAlone(status);
  if (view.firstChild !== page) screenPanel = null;
  if (view.firstChild !== page || (changed && !open)) draw();
  else fillValues();
  if (view.firstChild !== page) view.replaceChildren(page);
}
