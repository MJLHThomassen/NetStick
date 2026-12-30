// File previews. To support another file type, add an object with these functions to ADDONS:
//
//   matches(name)      Check if this add-on can open the file
//   open(name, blob)   Open the file. Returns null if that fails, or an object with any of:
//     { draw(canvas), text, facts: [[label, value], ...], colors: ["#rrggbb", ...] }
import { embroidery } from "./designs.js";

const IMAGE_TYPES = { png: "image/png", jpg: "image/jpeg", jpeg: "image/jpeg", gif: "image/gif", webp: "image/webp", bmp: "image/bmp" };
const extension = (name) => name.split(".").pop().toLowerCase();

const images = {
  matches: (name) => extension(name) in IMAGE_TYPES,
  async open(name, blob) {
    const url = URL.createObjectURL(new Blob([blob], { type: IMAGE_TYPES[extension(name)] }));
    try {
      const image = new Image();
      image.src = url;
      await image.decode();
      return {
        draw(canvas) {
          const scale = Math.min(canvas.width / image.width, canvas.height / image.height, 4);
          const w = image.width * scale, h = image.height * scale;
          canvas.getContext("2d").drawImage(image, (canvas.width - w) / 2, (canvas.height - h) / 2, w, h);
        },
        facts: [["Picture size", `${image.width} × ${image.height} pixels`]],
      };
    } finally {
      URL.revokeObjectURL(url);
    }
  },
};

const texts = {
  matches: (name) => /\.(txt|csv|md|log|nc|gcode|ngc|tap)$/i.test(name),
  open: async (name, blob) => ({ text: await blob.slice(0, 20000).text() }),
};

const ADDONS = [embroidery, images, texts];
const MAX_PREVIEW_BYTES = 20 * 1024 * 1024;

export const canPreview = (file) => file.size > 0 && file.size <= MAX_PREVIEW_BYTES && ADDONS.some((a) => a.matches(file.name));

const cache = new Map();

/**
 * Open the preview of a file.
 * @returns The preview, or null if the file can't be read
 */
export function openPreview(file) {
  const key = `${file.sha256}.${extension(file.name)}`;
  if (!cache.has(key)) {
    const work = (async () => {
      const response = await fetch(`/api/files/${file.id}/content`);
      if (!response.ok) throw new Error("Couldn't fetch the file");
      const addon = ADDONS.find((a) => a.matches(file.name));
      return addon.open(file.name, await response.blob());
    })().catch(() => {
      cache.delete(key);
      return null;
    });
    cache.set(key, work);
    if (cache.size > 200) cache.delete(cache.keys().next().value);
  }
  return cache.get(key);
}
