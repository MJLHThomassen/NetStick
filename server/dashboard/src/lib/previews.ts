// File previews. To support another file type, add a PreviewAddon to ADDONS.
import type { LibraryFile } from "../../../src/types.ts";
import { embroidery } from "./designs.ts";

export interface Preview {
  draw?: (canvas: HTMLCanvasElement) => void;
  text?: string;
  facts?: [label: string, value: string][];
  /** Colours to show under the preview, like "#ff0000". */
  colors?: string[];
}

export interface PreviewAddon {
  /** Check if this add-on can open the file. */
  matches: (name: string) => boolean;
  /**
   * Open the file.
   * @returns The preview, or null if the file can't be read
   */
  open: (name: string, blob: Blob) => Promise<Preview | null>;
}

const IMAGE_TYPES: Record<string, string> = {
  png: "image/png", jpg: "image/jpeg", jpeg: "image/jpeg", gif: "image/gif", webp: "image/webp", bmp: "image/bmp",
};
const extension = (name: string): string => name.split(".").pop()!.toLowerCase();

const images: PreviewAddon = {
  matches: (name) => Object.hasOwn(IMAGE_TYPES, extension(name)),
  async open(name, blob) {
    const url = URL.createObjectURL(new Blob([blob], { type: IMAGE_TYPES[extension(name)] }));
    try {
      const image = new Image();
      image.src = url;
      await image.decode();
      return {
        draw(canvas) {
          const scale = Math.min(canvas.width / image.width, canvas.height / image.height, 4);
          const w = image.width * scale;
          const h = image.height * scale;
          canvas.getContext("2d")!.drawImage(image, (canvas.width - w) / 2, (canvas.height - h) / 2, w, h);
        },
        facts: [["Picture size", `${image.width} × ${image.height} pixels`]],
      };
    } finally {
      URL.revokeObjectURL(url);
    }
  },
};

const texts: PreviewAddon = {
  matches: (name) => /\.(txt|csv|md|log|nc|gcode|ngc|tap)$/i.test(name),
  open: async (_name, blob) => ({ text: await blob.slice(0, 20000).text() }),
};

const ADDONS = [embroidery, images, texts];
const MAX_PREVIEW_BYTES = 20 * 1024 * 1024;

const addonFor = (name: string): PreviewAddon | undefined => ADDONS.find((addon) => addon.matches(name));

export const canPreview = (file: LibraryFile): boolean =>
  file.size > 0 && file.size <= MAX_PREVIEW_BYTES && addonFor(file.name) !== undefined;

const cache = new Map<string, Promise<Preview | null>>();

/**
 * Open the preview of a file.
 * @returns The preview, or null if the file can't be read
 */
export function openPreview(file: LibraryFile): Promise<Preview | null> {
  const key = `${file.sha256}.${extension(file.name)}`;
  const known = cache.get(key);
  if (known) return known;
  const work = (async () => {
    const response = await fetch(`/api/files/${file.id}/content`);
    if (!response.ok) throw new Error("Couldn't fetch the file");
    return addonFor(file.name)!.open(file.name, await response.blob());
  })().catch(() => {
    cache.delete(key);
    return null;
  });
  cache.set(key, work);
  if (cache.size > 200) cache.delete(cache.keys().next().value!);
  return work;
}
