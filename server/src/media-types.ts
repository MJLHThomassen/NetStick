// Files that the browser can open by itself.
const MEDIA = {
  image: {
    png: "image/png", jpg: "image/jpeg", jpeg: "image/jpeg", gif: "image/gif", webp: "image/webp", avif: "image/avif",
    bmp: "image/bmp", ico: "image/x-icon", svg: "image/svg+xml",
  },
  audio: {
    mp3: "audio/mpeg", wav: "audio/wav", ogg: "audio/ogg", oga: "audio/ogg", opus: "audio/ogg", m4a: "audio/mp4",
    aac: "audio/aac", flac: "audio/flac", weba: "audio/webm",
  },
  video: { mp4: "video/mp4", m4v: "video/mp4", webm: "video/webm", ogv: "video/ogg", mov: "video/quicktime", mkv: "video/x-matroska" },
  pdf: { pdf: "application/pdf" },
  page: { html: "text/html", htm: "text/html", xhtml: "application/xhtml+xml" },
} satisfies Record<string, Record<string, string>>;

export type MediaKind = keyof typeof MEDIA;

/**
 * Find out how the browser can open a file.
 * @returns The kind and content type, or null if the browser can't open it
 */
export function mediaOf(name: string): { kind: MediaKind; type: string } | null {
  const extension = name.split(".").pop()!.toLowerCase();
  for (const [kind, types] of Object.entries(MEDIA)) {
    if (Object.hasOwn(types, extension)) return { kind: kind as MediaKind, type: (types as Record<string, string>)[extension]! };
  }
  return null;
}
