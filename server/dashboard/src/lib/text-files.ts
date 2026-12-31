// Read and write text files. An edited file keeps its encoding and line endings, because some machines need them.

type Encoding = "utf-8" | "utf-16le" | "utf-16be" | "windows-1252";

export interface TextFormat {
  encoding: Encoding;
  /** True if the file starts with a byte order mark. */
  hasMark: boolean;
  lineEnd: string;
}

export interface TextFile {
  text: string;
  format: TextFormat;
}

/** Find out how the text is stored. */
function encodingOf(bytes: Uint8Array): [encoding: Encoding, hasMark: boolean] {
  if (bytes[0] === 0xff && bytes[1] === 0xfe) return ["utf-16le", true];
  if (bytes[0] === 0xfe && bytes[1] === 0xff) return ["utf-16be", true];
  return ["utf-8", bytes[0] === 0xef && bytes[1] === 0xbb && bytes[2] === 0xbf];
}

/**
 * Turn the bytes of a file into text.
 * @param isCut True if this is only the start of the file
 * @returns The text and its format, or null if it is not a text file
 */
export function readText(bytes: Uint8Array, isCut: boolean): TextFile | null {
  let [encoding, hasMark] = encodingOf(bytes);
  if (encoding === "utf-8" && bytes.includes(0)) return null;
  let text: string;
  try {
    // With "stream" it is no problem if the last letter is cut in half.
    text = new TextDecoder(encoding, { fatal: true }).decode(bytes, { stream: isCut });
  } catch {
    // Old text files from Windows. Other files have many control characters.
    if (hasMark || bytes.some((byte) => byte < 32 && ![9, 10, 12, 13, 27].includes(byte))) return null;
    encoding = "windows-1252";
    text = new TextDecoder(encoding).decode(bytes);
  }
  return { text, format: { encoding, hasMark, lineEnd: /\r\n|\r|\n/.exec(text)?.[0] ?? "\n" } };
}

/**
 * Write text in the old Windows encoding.
 * @returns The bytes, or null if it doesn't have all the letters
 */
function toWindows1252(text: string): Uint8Array | null {
  const letters = new TextDecoder("windows-1252").decode(Uint8Array.from({ length: 256 }, (_, byte) => byte));
  const bytes = Array.from(text, (letter) => letters.indexOf(letter));
  return bytes.includes(-1) ? null : Uint8Array.from(bytes);
}

function toUtf16(text: string, littleEndian: boolean): Uint8Array {
  const view = new DataView(new ArrayBuffer(text.length * 2));
  for (let i = 0; i < text.length; i++) view.setUint16(i * 2, text.charCodeAt(i), littleEndian);
  return new Uint8Array(view.buffer);
}

/** Turn text into the bytes of a file. */
export function writeText(text: string, { encoding, hasMark, lineEnd }: TextFormat): Uint8Array {
  const full = (hasMark ? "\ufeff" : "") + text.replace(/\r\n|\r|\n/g, lineEnd);
  if (encoding === "utf-16le" || encoding === "utf-16be") return toUtf16(full, encoding === "utf-16le");
  return (encoding === "windows-1252" && toWindows1252(full)) || new TextEncoder().encode(full);
}
