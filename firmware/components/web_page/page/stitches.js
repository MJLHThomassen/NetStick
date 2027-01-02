// Shows an embroidery design, and plays how it is sewn. The dashboard of the server uses this file too.
import { COTTON, getCloth, setCloth } from "./cloth.js";
import { drawDesign } from "./designs.js";
import { h, iconButton } from "./dom.js";
import { icon } from "./icons.js";

const PLAY_MS = 10000; // for every design
const MAX_ZOOM = 30;
const ZOOM_STEP = 1.5;

const clamp = (value, min, max) => Math.min(max, Math.max(min, value));

/** @returns A button to choose the color behind the design */
function makeClothPicker() {
  const input = h("input", { type: "color", "aria-label": "Background", oninput: () => choose(input.value) });
  const reset = h("button", { type: "button", title: "Back to the cotton color", onclick: () => choose(COTTON) }, "Reset");
  const choose = (color) => {
    setCloth(color);
    input.value = color;
    reset.hidden = color === COTTON;
  };
  choose(getCloth());
  return h("div", { class: "cloth-picker" }, reset, h("label", { title: "Choose the color behind the design" }, input, h("span", {}, "Background")));
}

/**
 * Make the drawing. Zoom with the wheel, two fingers or the buttons, and drag to move it.
 * @returns The element, and a function to draw a number of stitches
 */
function makeDrawing(design, label) {
  const canvas = h("canvas", { role: "img", "aria-label": label });
  const view = { zoom: 1, x: 0, y: 0 }; // x and y are in pixels of the canvas
  let stitches = design.stitches;

  const fit = h("button", { type: "button", title: "Show the whole design", onclick: () => reset() }, "Fit");
  const out = iconButton("minus", "Zoom out", () => zoomBy(1 / ZOOM_STEP));
  const into = iconButton("plus", "Zoom in", () => zoomBy(ZOOM_STEP));
  const box = h("div", { class: "cloth" }, canvas, makeClothPicker(), h("div", { class: "zoom" }, fit, out, into));

  const draw = () => {
    fit.hidden = out.disabled = view.zoom === 1;
    into.disabled = view.zoom === MAX_ZOOM;
    box.classList.toggle("zoomed", view.zoom > 1);
    if (canvas.width && canvas.height) drawDesign(canvas, design, { stitches, ...view });
  };
  const reset = () => {
    Object.assign(view, { zoom: 1, x: 0, y: 0 });
    draw();
  };
  /** Move the design, but keep it in the picture. */
  const moveTo = (x, y) => {
    view.x = clamp(x, canvas.width * (1 - view.zoom), 0);
    view.y = clamp(y, canvas.height * (1 - view.zoom), 0);
    draw();
  };
  /** Zoom in or out, and keep the given point of the canvas in the same place. */
  const zoomBy = (factor, x = canvas.width / 2, y = canvas.height / 2) => {
    const before = view.zoom;
    view.zoom = clamp(before * factor, 1, MAX_ZOOM);
    const change = view.zoom / before;
    moveTo(x - (x - view.x) * change, y - (y - view.y) * change);
  };

  new ResizeObserver(() => {
    canvas.width = Math.round(canvas.clientWidth * devicePixelRatio);
    canvas.height = Math.round(canvas.clientHeight * devicePixelRatio);
    reset();
  }).observe(canvas);

  /** @returns The place of a mouse or finger on the canvas */
  const getPlace = (event) => {
    const { left, top } = canvas.getBoundingClientRect();
    return { x: (event.clientX - left) * devicePixelRatio, y: (event.clientY - top) * devicePixelRatio };
  };
  canvas.addEventListener("wheel", (event) => {
    event.preventDefault();
    const { x, y } = getPlace(event);
    // Some browsers give lines and not pixels.
    const distance = event.deltaMode === WheelEvent.DOM_DELTA_LINE ? event.deltaY * 30 : event.deltaY;
    zoomBy(2 ** (-distance / 300), x, y);
  }, { passive: false });

  const pointers = new Map(); // the mouse or the fingers that are down now
  /** @returns The middle of the pointers, and the distance between the first two */
  const getPinch = () => {
    const [a, b = a] = pointers.values();
    return { x: (a.x + b.x) / 2, y: (a.y + b.y) / 2, distance: Math.hypot(a.x - b.x, a.y - b.y) };
  };
  canvas.onpointerdown = (event) => {
    if (event.button) return;
    canvas.setPointerCapture(event.pointerId);
    pointers.set(event.pointerId, getPlace(event));
  };
  canvas.onpointermove = (event) => {
    if (!pointers.has(event.pointerId)) return;
    const before = getPinch();
    pointers.set(event.pointerId, getPlace(event));
    const now = getPinch();
    moveTo(view.x + now.x - before.x, view.y + now.y - before.y);
    if (before.distance && now.distance) zoomBy(now.distance / before.distance, now.x, now.y);
  };
  canvas.onpointerup = canvas.onpointercancel = (event) => pointers.delete(event.pointerId);

  const show = (count) => {
    stitches = count;
    draw();
  };
  return { box, show };
}

/**
 * Make the buttons to play a design.
 * @param show Is called with the number of stitches to show
 */
function makePlayer(total, show) {
  const label = h("span", { class: "count" });
  const icons = [icon("play"), icon("pause")];
  const play = h("button", { type: "button", class: "play" }, icons);
  const slider = h("input", { type: "range", min: 0, max: total, title: "Stitches sewn so far", "aria-label": "Stitches sewn so far" });
  const back = iconButton("left", "One stitch back", () => stopAt(sewn - 1), "step-back");
  const forward = iconButton("right", "One stitch forward", () => stopAt(sewn + 1), "step-forward");
  let sewn = total, isPlaying = false, last;

  const setSewn = (count) => {
    sewn = clamp(count, 0, total);
    const all = total.toLocaleString("en");
    label.textContent = sewn === total ? `${all} stitches` : `${sewn.toLocaleString("en")} of ${all}`;
    slider.value = sewn;
    slider.style.setProperty("--part", sewn / total);
    slider.setAttribute("aria-valuetext", label.textContent);
    back.disabled = sewn === 0;
    forward.disabled = sewn === total;
    show(sewn);
  };
  const setPlaying = (on) => {
    isPlaying = on;
    last = undefined;
    play.title = on ? "Pause" : "Play the sewing";
    play.setAttribute("aria-label", play.title);
    icons.forEach((one, i) => one.toggleAttribute("hidden", on !== (i === 1)));
    if (on) requestAnimationFrame(step);
  };
  const step = (now) => {
    if (!isPlaying || !play.isConnected) return;
    setSewn(sewn + Math.ceil(total * (now - (last ?? now)) / PLAY_MS));
    last = now;
    if (sewn === total) setPlaying(false);
    else requestAnimationFrame(step);
  };
  const stopAt = (count) => {
    setPlaying(false);
    setSewn(count);
  };

  play.onclick = () => {
    if (!isPlaying && sewn === total) setSewn(0);
    setPlaying(!isPlaying);
  };
  slider.oninput = () => stopAt(Number(slider.value));
  stopAt(total);
  return h("div", { class: "player" }, play, back, slider, forward, label);
}

/**
 * Make a viewer for a design: the drawing, the player and the thread colors.
 * @param {import("./designs.js").Design} design
 * @param {string} label What the drawing is, for a screen reader
 * @returns {HTMLElement}
 */
export function makeStitchViewer(design, label) {
  const { box, show } = makeDrawing(design, label);
  const threads = h("div", { class: "threads", role: "img", "aria-label": "Thread colours in sewing order" }, design.blocks.map((block) => {
    const thread = h("i");
    thread.style.background = block.color;
    return thread;
  }));
  return h("div", { class: "stitches" }, box, makePlayer(design.stitches, show), threads);
}
