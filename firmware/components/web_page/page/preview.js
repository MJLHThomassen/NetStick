// Shows what is in a file: an embroidery design, a picture or text.
import { readFile } from "./api.js";
import { DESIGN_EXTENSION, drawDesign, measure, readDesign } from "./designs.js";
import { formatSize, h, toast } from "./dom.js";
import { icon } from "./icons.js";

const PICTURE = /\.(png|jpe?g|gif|webp|bmp)$/i;
const TEXT = /\.(txt|csv|md|log|nc|gcode|ngc|tap)$/i;
const MAX_SIZE = 8 * 1024 * 1024;
const MAX_THUMB_SIZE = 1024 * 1024;
const STITCHES_PER_MINUTE = 700;

const cache = new Map();
const boxes = new Map(); // the thumbnail that was drawn last, for every path
let loading = Promise.resolve(); // the stick reads one file at a time

/** Read a file. It can still have its old name on the stick, if the user just moved it. */
async function read(file) {
  try {
    return await readFile(file.path);
  } catch (error) {
    if (error.status !== 404 || !file.oldPath) throw error;
    return readFile(file.oldPath);
  }
}

/** @returns The path that the file has on the stick now */
const getPath = (file) => file.oldPath || file.path;

/** @returns A text that changes when the contents of the file can be different */
const getKey = (file) => [getPath(file), file.size, file.version].join("/");

/** @returns The text for a file without a thumbnail, like "PES" */
const getType = (file) => (file.name.includes(".") ? file.name.split(".").pop().toUpperCase().slice(0, 4) : "");

/** Get the contents of a file. Keeps the last files in memory. */
function load(file) {
  const key = getKey(file);
  if (!cache.has(key)) {
    const work = loading.then(() => read(file));
    loading = work.catch(() => {});
    work.catch(() => cache.delete(key));
    cache.set(key, work);
    if (cache.size > 100) cache.delete(cache.keys().next().value);
  }
  return cache.get(key);
}

async function drawPicture(canvas, blob) {
  const image = await createImageBitmap(blob);
  const scale = Math.min(canvas.width / image.width, canvas.height / image.height, 4);
  const width = image.width * scale, height = image.height * scale;
  canvas.getContext("2d").drawImage(image, (canvas.width - width) / 2, (canvas.height - height) / 2, width, height);
}

const thumbs = new IntersectionObserver((entries) => {
  for (const { isIntersecting, target } of entries) {
    if (!isIntersecting) continue;
    thumbs.unobserve(target);
    drawThumb(target).catch(() => target.replaceChildren(getType(target.file)));
  }
}, { rootMargin: "200px" });

async function drawThumb(box) {
  const file = box.file;
  const blob = await load(file);
  const canvas = h("canvas", { width: 88, height: 88 });
  if (DESIGN_EXTENSION.test(file.name)) {
    const design = readDesign(file.name, await blob.arrayBuffer());
    if (!design) throw new Error("not a design");
    drawDesign(canvas, design);
  } else {
    await drawPicture(canvas, blob);
  }
  box.replaceChildren(canvas);
  boxes.set(getPath(file), box);
  if (boxes.size > 500) boxes.delete(boxes.keys().next().value);
}

/** @returns A small picture of the file. It loads when it comes into view. */
export function thumbnail(file) {
  // Keep the old picture until the new one is drawn.
  const drawn = boxes.get(getPath(file));
  if (drawn && getKey(drawn.file) === getKey(file)) return drawn;
  const box = drawn || h("span", { class: "thumb" }, getType(file));
  if (file.size <= MAX_THUMB_SIZE && (DESIGN_EXTENSION.test(file.name) || PICTURE.test(file.name))) {
    box.file = file;
    thumbs.observe(box);
  }
  return box;
}

const fact = (name, value) => h("div", {}, h("dt", {}, name), h("dd", {}, value));

/** @returns Buttons to play the stitches of a design */
function makePlayer(canvas, design) {
  const label = h("span", { class: "small" });
  const slider = h("input", { type: "range", min: 0, max: design.stitches, value: design.stitches, "aria-label": "Stitches sewn so far" });
  const button = h("button", { type: "button" });
  let playing = false, last;

  const show = () => {
    const sewn = Number(slider.value), all = design.stitches.toLocaleString("en");
    drawDesign(canvas, design, sewn);
    slider.style.setProperty("--part", sewn / design.stitches);
    label.textContent = sewn === design.stitches ? all + " stitches" : `${sewn.toLocaleString("en")} of ${all}`;
  };
  const setPlaying = (on) => {
    playing = on;
    last = undefined;
    button.replaceChildren(icon(on ? "pause" : "play"));
    button.setAttribute("aria-label", on ? "Pause" : "Play the sewing");
    if (on) requestAnimationFrame(step);
  };
  const step = (now) => {
    if (!playing || !canvas.isConnected) return;
    // Every design takes 10 seconds.
    slider.value = Number(slider.value) + Math.ceil(design.stitches * (now - (last ?? now)) / 10000);
    last = now;
    show();
    if (Number(slider.value) >= design.stitches) setPlaying(false);
    else requestAnimationFrame(step);
  };
  button.onclick = () => {
    if (!playing && Number(slider.value) === design.stitches) slider.value = 0;
    setPlaying(!playing);
  };
  slider.oninput = () => { setPlaying(false); show(); };
  setPlaying(false);
  show();
  return h("div", { class: "player" }, button, slider, label);
}

function designFacts(design) {
  const { width, height } = measure(design);
  const colors = design.blocks.map((block) => block.color);
  return h("dl", { class: "facts" },
    fact("Design size", `${Math.round(width / 10)} × ${Math.round(height / 10)} mm`),
    fact("Sewing time", `About ${Math.ceil(design.stitches / STITCHES_PER_MINUTE)} min`),
    fact("Thread colours", h("span", { class: "threads" }, colors.slice(0, 6).map((color) => {
      const dot = h("i");
      dot.style.background = color;
      return dot;
    }), String(colors.length))));
}

/** Show a file in the picture box, with the details below it. */
async function fill(file, picture, extra) {
  if (file.size > MAX_SIZE || file.size === 0 || !(DESIGN_EXTENSION.test(file.name) || PICTURE.test(file.name) || TEXT.test(file.name))) {
    picture.replaceChildren(icon("file", 48), "There is no preview for this file.");
    return;
  }
  const blob = await load(file);
  const canvas = h("canvas", { width: 960, height: 720, role: "img", "aria-label": "Preview of " + file.name });
  if (TEXT.test(file.name)) {
    picture.replaceChildren(h("pre", {}, await blob.slice(0, 20000).text()));
  } else if (PICTURE.test(file.name)) {
    await drawPicture(canvas, blob);
    picture.replaceChildren(canvas);
  } else {
    const design = readDesign(file.name, await blob.arrayBuffer());
    if (!design) throw new Error("not a design");
    picture.replaceChildren(canvas);
    extra.replaceChildren(makePlayer(canvas, design), designFacts(design));
  }
}

async function download(file) {
  try {
    const url = URL.createObjectURL(await load(file));
    h("a", { href: url, download: file.name }).click();
    setTimeout(() => URL.revokeObjectURL(url), 10000);
  } catch (error) {
    toast(error.busy ? "The machine is saving something. Try again in a few seconds." : error.message);
  }
}

/**
 * Show a file.
 * @param server Address of the dashboard
 * @param buttons Extra buttons for the file
 * @returns The preview with its details
 */
export function showDetails(file, server, buttons) {
  const picture = h("div", { class: "picture" }, "Loading…");
  const extra = h("div", { class: "stack" });
  fill(file, picture, extra).catch((error) => {
    picture.textContent = error.busy ? "The machine is saving something. Open the file again in a few seconds." : "This file can't be shown.";
  });
  return h("div", { class: "preview" }, picture, h("div", { class: "details stack" },
    h("h2", {}, file.name),
    extra,
    h("div", { class: "row" },
      h("button", { type: "button", onclick: () => download(file) }, "Download"),
      !file.own && server && h("a", { class: "button", href: server }, "Open the server"),
      buttons),
    h("p", { class: "small" }, `${formatSize(file.size)}. `, file.own
      ? "This file is only on this stick. The server never changes it."
      : "This file comes from the server. You can rename, move or delete it on the server.")));
}
