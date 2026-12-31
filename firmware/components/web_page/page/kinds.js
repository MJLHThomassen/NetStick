// Tells what kind of file it is, so the page knows how to show it.
import { DESIGN_EXTENSION } from "./designs.js";

const KINDS = [
  ["design", DESIGN_EXTENSION],
  ["picture", /\.(png|jpe?g|jfif|gif|webp|avif|bmp|ico|svg)$/i],
  // web_page_media.c has the same extensions for sound and video.
  ["sound", /\.(mp3|wav|ogg|oga|opus|m4a|aac|flac|weba)$/i],
  ["video", /\.(mp4|m4v|mov|webm|ogv)$/i],
  ["pdf", /\.pdf$/i],
  ["page", /\.(html?|xhtml)$/i],
  ["text", /\.(txt|csv|tsv|md|log|json|xml|ya?ml|toml|ini|cfg|conf|srt|vtt|css|m?js|ts|py|c|h|cpp|sh|bat|nc|gcode|ngc|tap)$/i],
];

// The browser finds out the type of other files by itself.
const TYPES = { svg: "image/svg+xml", pdf: "application/pdf", html: "text/html", htm: "text/html", xhtml: "application/xhtml+xml" };

/** @returns "design", "picture", "sound", "video", "pdf", "page", "text", or "" if the page can't show it */
export const getKind = (name) => KINDS.find(([, extensions]) => extensions.test(name))?.[0] ?? "";

/** @returns The type for the browser, or "" if it can find it out */
export const getContentType = (name) => TYPES[name.split(".").pop().toLowerCase()] ?? "";
