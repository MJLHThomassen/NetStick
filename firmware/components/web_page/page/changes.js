// Sends changes to the stick, one by one. A change waits a few seconds first, so that Undo is easy.
import { hideToast, toast } from "./dom.js";

const UNDO_TIME = 6000;
const TRY_AGAIN = 3000;

const queue = [];
let held = null; // the change that can still be undone
let heldTimer;
let working = false;
let onUpdate = () => {};
let onDone = () => {};
let onFail = () => {};

/** What the queue is doing: the number of changes, why it waits, and the progress of an upload. */
export const progress = { count: 0, waiting: "", part: 0 };

/** Set the functions that are called when the progress changes, when all changes are done, and when a change failed. */
export function listen(update, done, fail) {
  onUpdate = update;
  onDone = done;
  onFail = fail;
}

/** @returns true if there are changes that the stick doesn't have yet */
export const isPending = () => held !== null || queue.length > 0;

function update(changes = {}) {
  Object.assign(progress, changes, { count: queue.length });
  onUpdate();
}

/** Send the change that could still be undone. */
export function sendHeld() {
  if (!held) return;
  clearTimeout(heldTimer);
  hideToast();
  queue.push(held);
  held = null;
  work();
}

/**
 * Make a change that can be undone.
 * @param run Sends the change to the stick
 * @param undo Puts the page back
 */
export function change(text, run, undo) {
  sendHeld();
  held = { run };
  heldTimer = setTimeout(sendHeld, UNDO_TIME);
  toast(text, () => {
    clearTimeout(heldTimer);
    held = null;
    undo();
    if (!isPending()) onDone();
  });
}

/**
 * Stop all changes after one that failed. They can be about a file that now has another name than the page thinks.
 */
function stopAll(text) {
  const amount = queue.length - 1 + (held ? 1 : 0);
  clearTimeout(heldTimer);
  held = null;
  queue.length = 0;
  toast(amount ? text + " The changes after it are not made either." : text);
  onFail();
}

/** Send a change right away. */
export function changeNow(run) {
  sendHeld();
  queue.push({ run });
  work();
}

const wait = (time) => new Promise((resolve) => setTimeout(resolve, time));

async function work() {
  update();
  if (working) return;
  working = true;
  while (queue.length) {
    try {
      await queue[0].run((part) => update({ part, waiting: "" }));
    } catch (error) {
      if (error.busy || error instanceof TypeError) {
        update({ waiting: error.busy ? "drive" : "stick", part: 0 });
        await wait(TRY_AGAIN);
        continue;
      }
      stopAll(error.message);
    }
    queue.shift();
    update({ waiting: "", part: 0 });
  }
  working = false;
  if (!isPending()) onDone();
}

addEventListener("beforeunload", (event) => {
  sendHeld();
  if (isPending()) event.preventDefault();
});
