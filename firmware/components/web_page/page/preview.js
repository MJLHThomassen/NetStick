// Shows what is in a file, like an embroidery design, a picture or a song.
import { getMediaUrl, readFile } from "./api.js";
import { drawDesign, measure, readDesign } from "./designs.js";
import { formatSize, h, toast } from "./dom.js";
import { icon } from "./icons.js";
import { getContentType, getKind } from "./kinds.js";

const MAX_SIZE = 20 * 1024 * 1024;
const MAX_CACHE_SIZE = 40 * 1024 * 1024;
const MAX_MEDIA_SIZE = 2 ** 31 - 1; // the stick can't jump to a place after this
const MAX_TEXT_SIZE = 100000;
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

const sizes = new Map(); // of the files in the cache

/** Forget the oldest files if there are too many, but keep the newest one. */
function makeRoom() {
  let total = 0;
  for (const key of cache.keys()) total += sizes.get(key);
  for (const key of cache.keys()) {
    if (cache.size === 1 || (total <= MAX_CACHE_SIZE && cache.size <= 100)) return;
    total -= sizes.get(key);
    cache.delete(key);
    sizes.delete(key);
  }
}

/** Get the contents of a file. Keeps the last files in memory. */
function load(file) {
  const key = getKey(file);
  if (!cache.has(key)) {
    const work = loading.then(() => read(file));
    loading = work.catch(() => {});
    work.catch(() => { cache.delete(key); sizes.delete(key); });
    cache.set(key, work);
    sizes.set(key, file.size);
    makeRoom();
  }
  return cache.get(key);
}

/** @returns The address of the contents, for an image or frame. Without a file name, the browser needs the type. */
const makeUrl = (file, blob) => URL.createObjectURL(new Blob([blob], { type: getContentType(file.name) }));

/** Draw a picture in the middle of the canvas. */
async function drawPicture(canvas, file, blob) {
  const image = new Image();
  image.src = makeUrl(file, blob);
  try {
    await image.decode();
  } finally {
    URL.revokeObjectURL(image.src);
  }
  // Some SVG files don't have a size.
  const imageWidth = image.width || canvas.width, imageHeight = image.height || canvas.height;
  const scale = Math.min(canvas.width / imageWidth, canvas.height / imageHeight, 4);
  const width = imageWidth * scale, height = imageHeight * scale;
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
  if (getKind(file.name) === "design") {
    const design = readDesign(file.name, await blob.arrayBuffer());
    if (!design) throw new Error("not a design");
    drawDesign(canvas, design);
  } else {
    await drawPicture(canvas, file, blob);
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
  if (file.size <= MAX_THUMB_SIZE && ["design", "picture"].includes(getKind(file.name))) {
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

/** @returns true if the stick can't read the file now, but can do it in a moment */
async function isBusy(url) {
  try {
    const { status } = await fetch(url, { headers: { Range: "bytes=0-0" } });
    return status === 423 || status === 503;
  } catch {
    return false;
  }
}

/** @returns A player for a sound or video. It gets the file from the stick in small parts. */
function makeMediaPlayer(file, kind, onfail) {
  const url = getMediaUrl(getPath(file));
  const player = h(kind === "video" ? "video" : "audio", { src: url, controls: true, preload: "metadata", playsinline: true, "aria-label": file.name });
  let time = 0, isPlaying = false;
  player.ontimeupdate = player.onseeking = () => { if (!player.error && player.currentTime > 0) time = player.currentTime; };
  player.onplay = () => { isPlaying = true; };
  player.onpause = () => { if (!player.error) isPlaying = false; };
  player.onerror = async () => {
    // Wait until the stick can read the file again, and go on at the same place.
    while (player.isConnected && await isBusy(url)) await new Promise((done) => setTimeout(done, 2000));
    if (!player.isConnected) return;
    if (player.dataset.failed === String(time)) return onfail(); // it failed at this place before
    player.dataset.failed = time;
    player.src = url;
    player.currentTime = time;
    if (isPlaying) player.play().catch(() => {});
  };
  return player;
}

/** @returns A box that shows a PDF or web page. Scripts in a web page can't run. */
function makeFrame(file, kind, url) {
  if (kind === "pdf" && navigator.pdfViewerEnabled === false) return h("a", { class: "button", href: url, target: "_blank" }, "Open the PDF");
  const frame = h("iframe", { title: file.name });
  if (kind === "page") frame.setAttribute("sandbox", ""); // an empty value blocks everything
  frame.src = url;
  return frame;
}

const viewers = {
  async design(file, blob, extra) {
    const canvas = h("canvas", { width: 960, height: 720, role: "img", "aria-label": "Preview of " + file.name });
    const design = readDesign(file.name, await blob.arrayBuffer());
    if (!design) throw new Error("not a design");
    extra.replaceChildren(makePlayer(canvas, design), designFacts(design));
    return canvas;
  },
  async picture(file, blob) {
    const image = h("img", { src: makeUrl(file, blob), alt: "Preview of " + file.name });
    await image.decode();
    return image;
  },
  text: async (file, blob) => h("pre", {}, await blob.slice(0, MAX_TEXT_SIZE).text()),
  pdf: (file, blob) => makeFrame(file, "pdf", makeUrl(file, blob)),
  page: (file, blob) => makeFrame(file, "page", makeUrl(file, blob)),
};

/** Show a file in the picture box, with the details below it. */
async function fill(file, picture, extra) {
  const kind = getKind(file.name);
  const isMedia = kind === "sound" || kind === "video";
  if (!kind || file.size === 0 || file.size > (isMedia ? MAX_MEDIA_SIZE : MAX_SIZE)) {
    picture.replaceChildren(icon("file", 48), kind && file.size > MAX_SIZE ? "This file is too large for a preview." : "There is no preview for this file.");
    return;
  }
  if (isMedia) {
    picture.replaceChildren(makeMediaPlayer(file, kind, () => { picture.textContent = "This browser can't play the file."; }));
    return;
  }
  picture.replaceChildren(await viewers[kind](file, await load(file), extra));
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
