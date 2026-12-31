// File previews. The browser shows pictures, sound, video and PDF by itself, see media-types.ts.
// To draw another type of file, add a PreviewAddon to ADDONS.
import { mediaOf } from "../../../src/media-types.ts";
import type { LibraryFile } from "../../../src/types.ts";
import { embroidery } from "./designs.ts";
import { readText } from "./text-files.ts";

/** A file to show. It can be in the library or on a stick. */
export interface Source {
  name: string;
  size: number;
  /** Is different if the contents are different. */
  key: string;
  url: string;
}

/** How to draw an embroidery design. Pictures ignore this. */
export interface DrawOptions {
  /** Number of stitches to draw, in the order the machine sews them. */
  stitches?: number;
  /** Draw a + at the last stitch, if the design is not finished. */
  showNeedle?: boolean;
  zoom?: number;
  /** How far the design is moved, in pixels of the canvas. */
  x?: number;
  y?: number;
}

export interface Preview {
  draw: (canvas: HTMLCanvasElement, options?: DrawOptions) => void;
  /** Number of stitches, for a design that can be played. */
  stitches?: number;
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

const ADDONS = [embroidery];
const MAX_DRAW_BYTES = 20 * 1024 * 1024;
/** Text files can be very long, so we only show the start. */
const MAX_TEXT_BYTES = 64 * 1024;

export const sourceOf = (file: LibraryFile): Source =>
  ({ name: file.name, size: file.size, key: file.sha256, url: `/api/files/${file.id}/content` });
/** The address for the browser to show the file, and not download it. */
export const viewUrl = (source: Source): string => `${source.url}?view`;

const addonFor = (name: string): PreviewAddon | undefined => ADDONS.find((addon) => addon.matches(name));
const isPicture = (name: string): boolean => mediaOf(name)?.kind === "image";

/** Check if we can draw a small picture of this file. */
export const canDraw = ({ name, size }: Source): boolean =>
  size > 0 && size <= MAX_DRAW_BYTES && (isPicture(name) || addonFor(name) !== undefined);

/**
 * Open a picture.
 * @returns The preview, or null if the picture has no size, like some SVG files
 */
async function openPicture(source: Source): Promise<Preview | null> {
  const image = new Image();
  image.src = viewUrl(source);
  await image.decode();
  const { naturalWidth: width, naturalHeight: height } = image;
  if (!width || !height) return null;
  return {
    draw(canvas) {
      const scale = Math.min(canvas.width / width, canvas.height / height, 4);
      canvas.getContext("2d")!
        .drawImage(image, (canvas.width - width * scale) / 2, (canvas.height - height * scale) / 2, width * scale, height * scale);
    },
  };
}

const cache = new Map<string, Promise<Preview | null>>();

/**
 * Open a preview that we can draw.
 * @returns The preview, or null if the file can't be read
 */
export function openPreview(source: Source): Promise<Preview | null> {
  const key = `${source.key}.${source.name.split(".").pop()!.toLowerCase()}`;
  const known = cache.get(key);
  if (known) return known;
  const work = (async () => {
    if (isPicture(source.name)) return openPicture(source);
    const response = await fetch(source.url);
    if (!response.ok) throw new Error("Couldn't fetch the file");
    return addonFor(source.name)!.open(source.name, await response.blob());
  })().catch(() => {
    cache.delete(key);
    return null;
  });
  cache.set(key, work);
  if (cache.size > 200) cache.delete(cache.keys().next().value!);
  return work;
}

/**
 * Read the start of a text file.
 * @returns The text and if there is more, or null if it is not a text file
 */
export async function openText(source: Source): Promise<{ text: string; more: boolean } | null> {
  if (!source.size) return { text: "", more: false };
  const response = await fetch(source.url, { headers: { Range: `bytes=0-${MAX_TEXT_BYTES - 1}` } });
  if (!response.ok) throw new Error("Couldn't fetch the file");
  const more = source.size > MAX_TEXT_BYTES;
  const found = readText(new Uint8Array(await response.arrayBuffer()), more);
  return found && { text: found.text, more };
}
