// Shows how the screen of the stick looks. The stick draws the pictures itself.
import { getScreenPicture } from "./api.js";
import { h, iconButton } from "./dom.js";

const LONG = 160;
const SHORT = 80;
const BAR_HEIGHT = 3;
const BAR_GAP = 3;
const DRAW_TIME = 100;
const FIRST_PAGE = ["links", "Connections"]; // the screen shows this one if every page is off

/** Draw the pixels of the stick. Every pixel has 5 bits red, 6 bits green and 5 bits blue. */
function drawPixels(context, buffer) {
  const pixels = new DataView(buffer);
  const image = context.createImageData(context.canvas.width, context.canvas.height);
  for (let i = 0; i < LONG * SHORT; i++) {
    const color = pixels.getUint16(i * 2, true);
    image.data.set([(color >> 11) * 255 / 31, (color >> 5 & 63) * 255 / 63, (color & 31) * 255 / 31, 255], i * 4);
  }
  context.putImageData(image, 0, 0);
}

/** Draw the time bar, with one piece for every page. screen_turns.c does the same on the stick. */
function drawBar(context, count, index, part) {
  const { width, height } = context.canvas;
  for (let i = 0; i < count; i++) {
    const left = Math.floor((width + BAR_GAP) * i / count);
    const size = Math.floor((width + BAR_GAP) * (i + 1) / count) - BAR_GAP - left;
    context.fillStyle = "#3a404c";
    context.fillRect(left, height - BAR_HEIGHT, size, BAR_HEIGHT);
    context.fillStyle = "#fff";
    context.fillRect(left, height - BAR_HEIGHT, i < index ? size : i === index ? Math.round(size * part) : 0, BAR_HEIGHT);
  }
}

/**
 * Make the preview. It goes through the pages like the screen does.
 * @param screen The settings. The preview reads them again after update().
 * @param getPages Gives the pages that are on, as [name, text]
 * @returns The element, and update(name) to call after a change. With a name, that page is shown.
 */
export function makePreview(screen, getPages) {
  const canvas = h("canvas", { role: "img" });
  const context = canvas.getContext("2d");
  const stick = h("div", { class: "stick" }, canvas);
  const title = h("strong", {});
  const text = h("span", { class: "small" });
  const buttons = h("span", { class: "row" });
  let pages = [];
  let index = 0;
  let playing = true;
  let part = 0;      // how much of the time of this page is over, from 0 to 1
  let request = 0;   // a newer request makes an older answer useless

  const isLoading = () => part < 0;

  /** Get the picture of the page. */
  async function load() {
    const id = ++request;
    const isUpright = screen.turn % 180 !== 0;
    const [name, pageTitle] = pages[index];
    part = -1;
    let buffer = null;
    let message = `Page ${index + 1} of ${pages.length}`;
    try {
      buffer = await getScreenPicture(name, isUpright);
    } catch (error) {
      message = error instanceof TypeError ? "The stick doesn't answer." : error.message;
    }
    if (id !== request) return;
    [canvas.width, canvas.height] = isUpright ? [SHORT, LONG] : [LONG, SHORT];
    if (buffer) drawPixels(context, buffer);
    canvas.setAttribute("aria-label", pageTitle);
    stick.dataset.turn = screen.turn;
    title.textContent = pageTitle;
    text.textContent = message;
    part = 0;
    drawBar(context, pages.length, index, part);
  }

  function step(by) {
    index = (index + by + pages.length) % pages.length;
    load();
  }

  function drawButtons() {
    buttons.replaceChildren(
      iconButton("left", "Previous page", () => step(-1)),
      iconButton(playing ? "pause" : "play", playing ? "Pause" : "Play", () => { playing = !playing; drawButtons(); buttons.children[1].focus(); }),
      iconButton("right", "Next page", () => step(1)));
  }

  function update(name) {
    const shown = name || pages[index]?.[0];
    pages = getPages();
    if (!pages.length) pages = [FIRST_PAGE];
    index = Math.max(0, pages.findIndex(([page]) => page === shown));
    load();
  }

  let wasConnected = false;
  const timer = setInterval(() => {
    if (wasConnected && !canvas.isConnected) return clearInterval(timer);
    wasConnected = canvas.isConnected;
    if (!playing || isLoading() || document.hidden) return;
    part += DRAW_TIME / 1000 / screen.seconds;
    if (part >= 1) return step(1);
    drawBar(context, pages.length, index, part);
  }, DRAW_TIME);

  drawButtons();
  update();
  return { update, element: h("div", { class: "screen-preview" }, h("div", { class: "stick-room" }, stick), h("div", { class: "row" }, h("div", {}, title, text), buttons)) };
}
