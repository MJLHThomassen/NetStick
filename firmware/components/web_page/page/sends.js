// Puts files that are only on the stick on the server. The stick sends one file at a time.
import { sendToServer } from "./api.js";
import { isPending } from "./changes.js";
import { toast } from "./dom.js";

const queue = [];      // the paths that still have to go to the server. The stick sends the first one.
let isStarted = false; // the stick has the first one
let skip = false;      // the next status can be from before the start
let part = 0;
let canReplace = false;
let question = null;   // the server has a different file with this name, so the user has to choose
let onchange = () => {};

const nameOf = (path) => path.slice(path.lastIndexOf("/") + 1);

/** Call a function when the state of a file changes. */
export const onSend = (callback) => { onchange = callback; };

/** @returns For example "Sending to the server, 40%", or "" if the file doesn't have to go to the server */
export function getSendText(path) {
  if (!queue.includes(path)) return "";
  return queue[0] === path && part > 0 ? `Sending to the server, ${Math.floor(part * 100)}%` : "Waiting to go to the server";
}

/** @returns A question for the user as { name, replace, skip }, or null */
export const getSendQuestion = () => question;

/** Put files on the server, one after the other. */
export function addSends(paths) {
  queue.push(...paths.filter((path) => !queue.includes(path)));
  onchange();
}

/** Stop with the first file, and go on with the next one. */
function finish(text) {
  queue.shift();
  [isStarted, part, canReplace, question] = [false, 0, false, null];
  if (text) toast(text);
}

/** Ask what to do if the server has a different file with this name. */
function ask() {
  isStarted = false;
  question = {
    name: nameOf(queue[0]),
    replace: () => { [canReplace, question] = [true, null]; onchange(); },
    skip: () => { finish(""); onchange(); },
  };
}

async function start() {
  try {
    await sendToServer(queue[0], canReplace);
    isStarted = true;
    skip = true;
  } catch (error) {
    if (error.busy || error instanceof TypeError) return; // try again with the next status
    finish(`${nameOf(queue[0])} is not on the server. ${error.message}`);
  }
}

/** Look how far the stick is, and start the next file. */
export async function updateSends(status) {
  if (!queue.length || question) return;
  if (skip) {
    skip = false;
    return;
  }
  const { state, path, message, exists, sent, total } = status.send;
  if (isStarted) {
    if (path !== queue[0]) isStarted = false; // the stick restarted
    else if (state === "done") finish(nameOf(path) + " is on the server now");
    else if (state === "failed" && exists) ask();
    else if (state === "failed") finish(`${nameOf(path)} is not on the server. ${message}`);
    else part = total ? sent / total : 0;
  }
  if (!isStarted && !question && queue.length && !isPending()) await start();
  onchange();
}

addEventListener("beforeunload", (event) => {
  // The stick finishes the first file by itself.
  if (queue.length > (isStarted ? 1 : 0)) event.preventDefault();
});
