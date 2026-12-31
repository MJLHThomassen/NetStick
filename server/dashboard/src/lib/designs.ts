// Embroidery file readers and drawing, taken from Embroidery Connect
// (https://github.com/deantonious/embroidery-connect, main/web/index.html).
//
// MIT License. Copyright (c) 2026 deantonious
// The full licence text is in THIRD-PARTY-NOTICES.md at the top of this repository.
//
// Each reader turns a design file into:
//   { blocks: [{ color: "#rrggbb", lines: [[x0, y0, x1, y1, ...], ...] }], stitches: number }
// Coordinates are in 0.1 mm. A "block" is one thread colour; a "line" is a run of stitches
// without a jump in between.

import type { DrawOptions, PreviewAddon } from "./previews.ts";

interface Block {
  color: string;
  lines: number[][];
}

interface Design {
  blocks: Block[];
  stitches: number;
}

/** The 64 thread colors of the Brother PEC palette, by index. */
const PEC_PALETTE = (
  "000000 1a0a94 0f75ff 00934c babdfe ec0000 e4995a cc48ab fdc4fa dd84cd " +
  "6bd38a e4a945 ffbd42 ffe600 6cd900 c1a941 b5ad97 ba9c5f faf59e 808080 " +
  "000000 001cdf df00b8 626262 69260d ff0060 bf8200 f39178 ff6805 f0f0f0 " +
  "c832cd b0bf9b 65bfeb ffba04 fff06c feca15 f38101 37a923 23465f a6a695 " +
  "cebfa6 96aa02 ffe3c6 ff99d7 007004 edccfb c089d8 e7d9b4 e90e86 cf6829 " +
  "408615 db1797 ffa704 b9ffff 228927 b612cd 00aa00 fea9dc fed510 0097df " +
  "ffff84 cfe774 ffc864 ffc8c8 ffc8c8"
).split(" ");

/** Stand-in colors for formats that don't store real thread colors. */
const DEFAULT_COLORS = "1f4fbf d62828 2a9d4b f2b705 7b2cbf ef6c00 00a6a6 e91e63 5d4037 222222".split(" ");

/** Collects stitches into color blocks and lines while a reader walks a file. */
class DesignBuilder {
  design: Design = { blocks: [], stitches: 0 };
  block: Block | null = null;
  line: number[] | null = null;
  x = 0;
  y = 0;

  newColor(hex = DEFAULT_COLORS[0]!): void {
    this.block = { color: "#" + hex, lines: [] };
    this.design.blocks.push(this.block);
    this.line = null;
  }

  /** Moves by (dx, dy). A jump moves without sewing and ends the current line. */
  move(dx: number, dy: number, isJump = false): void {
    if (!this.block) this.newColor();
    if (isJump) {
      this.line = null;
    } else {
      if (!this.line) {
        this.line = [this.x, this.y];
        this.block!.lines.push(this.line);
      }
      this.line.push(this.x + dx, this.y + dy);
      this.design.stitches++;
    }
    this.x += dx;
    this.y += dy;
  }
}

/** Reads a byte as a signed number (-128..127). */
const signedByte = (value: number): number => (value > 127 ? value - 256 : value);

/**
 * Brother PEC stitch data. PES files contain a PEC section, so this reads both.
 * `start` is where the PEC section begins in the file.
 */
function readPec(bytes: Uint8Array, start: number): Design {
  const builder = new DesignBuilder();
  const colorCount = bytes[start + 48]! + 1;
  const colors: (string | undefined)[] = [];
  for (let i = 0; i < colorCount; i++) colors.push(PEC_PALETTE[bytes[start + 49 + i]! % 65]);
  let colorIndex = 0;
  builder.newColor(colors[0]);

  // Each coordinate is either one byte (7-bit) or two bytes (12-bit, flagged
  // by the top bit). Flag bits 0x30 on a long coordinate mark a jump or trim.
  let i = start + 532;
  while (i + 1 < bytes.length) {
    let a = bytes[i++]!;
    let b = bytes[i++]!;
    if (a === 0xff && b === 0x00) break; // end of design
    if (a === 0xfe && b === 0xb0) {      // color change
      i++;
      colorIndex = (colorIndex + 1) % colorCount;
      builder.newColor(colors[colorIndex]);
      continue;
    }

    let flags = 0, dx: number, dy: number;
    if (a & 0x80) {
      flags |= a & 0x30;
      dx = ((a & 0x0f) << 8) | b;
      if (dx & 0x800) dx -= 0x1000;
      b = bytes[i++]!;
    } else {
      dx = a > 63 ? a - 128 : a;
    }
    if (b & 0x80) {
      flags |= b & 0x30;
      dy = ((b & 0x0f) << 8) | bytes[i++]!;
      if (dy & 0x800) dy -= 0x1000;
    } else {
      dy = b > 63 ? b - 128 : b;
    }
    builder.move(dx, dy, flags !== 0);
  }
  return builder.design;
}

/** Janome JEF. Thread colors are stand-ins: the Janome palette isn't included. */
function readJef(bytes: Uint8Array, view: DataView): Design {
  const builder = new DesignBuilder();
  const colorCount = view.getUint32(24, true);
  const colors: (string | undefined)[] = [];
  for (let i = 0; i < colorCount; i++) {
    colors.push(DEFAULT_COLORS[view.getUint32(116 + 4 * i, true) % DEFAULT_COLORS.length]);
  }
  let colorIndex = 0;
  builder.newColor(colors[0] || DEFAULT_COLORS[0]);

  let i = view.getUint32(0, true); // offset of the stitch data
  while (i + 1 < bytes.length) {
    const a = bytes[i++]!;
    const b = bytes[i++]!;
    if (a !== 0x80) {
      builder.move(signedByte(a), -signedByte(b));
      continue;
    }
    // 0x80 starts a command: 0x10 end, 0x01 color change, anything else a jump.
    if (b === 0x10) break;
    const dx = signedByte(bytes[i++]!);
    const dy = -signedByte(bytes[i++]!);
    if (b === 0x01) {
      colorIndex++;
      builder.newColor(colors[colorIndex % colorCount] || DEFAULT_COLORS[colorIndex % DEFAULT_COLORS.length]);
    } else {
      builder.move(dx, dy, true);
    }
  }
  return builder.design;
}

/** Melco EXP. Stores no colors. */
function readExp(bytes: Uint8Array): Design {
  const builder = new DesignBuilder();
  let colorIndex = 0;
  builder.newColor(DEFAULT_COLORS[0]);

  let i = 0;
  while (i + 1 < bytes.length) {
    const a = bytes[i++]!;
    const b = bytes[i++]!;
    if (a !== 0x80) {
      builder.move(signedByte(a), -signedByte(b));
      continue;
    }
    // 0x80 starts a command: bit 0 set is a color change, otherwise a jump.
    const dx = signedByte(bytes[i++]!);
    const dy = -signedByte(bytes[i++]!);
    if (b & 0x01) {
      colorIndex++;
      builder.newColor(DEFAULT_COLORS[colorIndex % DEFAULT_COLORS.length]);
    } else {
      builder.move(dx, dy, true);
    }
  }
  return builder.design;
}

/** Tajima DST. Stores no colors. Each stitch is 3 bytes in balanced ternary. */
function readDst(bytes: Uint8Array): Design {
  const builder = new DesignBuilder();
  let colorIndex = 0;
  builder.newColor(DEFAULT_COLORS[0]);

  // [bit, value] pairs for byte 1 and byte 2 of a record.
  const X1: [number, number][] = [[0x01, 1], [0x02, -1], [0x04, 9], [0x08, -9]];
  const Y1: [number, number][] = [[0x80, 1], [0x40, -1], [0x20, 9], [0x10, -9]];
  const X2: [number, number][] = [[0x01, 3], [0x02, -3], [0x04, 27], [0x08, -27]];
  const Y2: [number, number][] = [[0x80, 3], [0x40, -3], [0x20, 27], [0x10, -27]];
  const sum = (byte: number, table: [bit: number, value: number][]): number => table.reduce((total, [bit, value]) => (byte & bit ? total + value : total), 0);

  for (let i = 512; i + 2 < bytes.length; i += 3) { // stitch data starts after a 512-byte header
    const [a, b, c] = [bytes[i]!, bytes[i + 1]!, bytes[i + 2]!];
    if ((c & 0xf3) === 0xf3) break;                                  // end of design
    if ((c & 0xc3) === 0xc3) {                                       // color change
      colorIndex++;
      builder.newColor(DEFAULT_COLORS[colorIndex % DEFAULT_COLORS.length]);
      continue;
    }
    let dx = sum(a, X1) + sum(b, X2);
    let dy = sum(a, Y1) + sum(b, Y2);
    if (c & 0x04) dx += 81;
    if (c & 0x08) dx -= 81;
    if (c & 0x20) dy += 81;
    if (c & 0x10) dy -= 81;
    builder.move(dx, -dy, (c & 0x80) !== 0);
  }
  return builder.design;
}

const DESIGN_EXTENSION = /\.(pes|pec|jef|dst|exp)$/i;

/** Reads a design file. Returns null for other files or ones that can't be read. */
function readDesign(name: string, buffer: ArrayBuffer): Design | null {
  const match = name.match(DESIGN_EXTENSION);
  if (!match) return null;
  const bytes = new Uint8Array(buffer);
  const view = new DataView(buffer);
  try {
    let design: Design;
    switch (match[1]!.toLowerCase()) {
      case "pes": design = readPec(bytes, view.getUint32(8, true)); break;
      case "pec": design = readPec(bytes, 8); break;
      case "jef": design = readJef(bytes, view); break;
      case "exp": design = readExp(bytes); break;
      default:    design = readDst(bytes);
    }
    design.blocks = design.blocks.filter((block) => block.lines.length > 0);
    return design.stitches > 0 ? design : null;
  } catch {
    return null;
  }
}


/** Get the position and size of a design in 0.1 mm. */
function measure(design: Design): { minX: number; minY: number; width: number; height: number } {
  let minX = Infinity, minY = Infinity, maxX = -Infinity, maxY = -Infinity;
  for (const block of design.blocks) {
    for (const line of block.lines) {
      for (let i = 0; i < line.length; i += 2) {
        minX = Math.min(minX, line[i]!);
        maxX = Math.max(maxX, line[i]!);
        minY = Math.min(minY, line[i + 1]!);
        maxY = Math.max(maxY, line[i + 1]!);
      }
    }
  }
  return { minX, minY, width: maxX - minX, height: maxY - minY };
}

/** Draw a design in the center of a canvas. */
function drawDesign(canvas: HTMLCanvasElement, design: Design, { stitches = Infinity, showNeedle = false, zoom = 1, x = 0, y = 0 }: DrawOptions = {}): void {
  const ctx = canvas.getContext("2d")!;
  const W = canvas.width, H = canvas.height;
  const { minX, minY, width, height } = measure(design);
  const scale = zoom * Math.min((W * 0.9) / (width || 1), (H * 0.9) / (height || 1));
  const offsetX = (W * zoom - width * scale) / 2 - minX * scale + x;
  const offsetY = (H * zoom - height * scale) / 2 - minY * scale + y;
  ctx.clearRect(0, 0, W, H);
  ctx.lineCap = ctx.lineJoin = "round";
  ctx.lineWidth = Math.max(W / 300, scale * 3.5); // roughly the width of a thread
  let left = stitches;
  const [first] = design.blocks[0]!.lines;
  let needle: [x: number, y: number] = [first![0]! * scale + offsetX, first![1]! * scale + offsetY];
  for (const block of design.blocks) {
    ctx.strokeStyle = block.color;
    ctx.beginPath();
    for (const line of block.lines) {
      if (left <= 0) break;
      ctx.moveTo(line[0]! * scale + offsetX, line[1]! * scale + offsetY);
      for (let i = 2; i < line.length && left > 0; i += 2, left--) {
        needle = [line[i]! * scale + offsetX, line[i + 1]! * scale + offsetY];
        ctx.lineTo(...needle);
      }
    }
    ctx.stroke();
  }
  if (showNeedle && stitches < design.stitches) drawNeedle(ctx, ...needle);
}

/** Draw a + with a light edge, so it is visible on every color. */
function drawNeedle(ctx: CanvasRenderingContext2D, x: number, y: number): void {
  const size = ctx.canvas.width / 45;
  ctx.lineCap = "butt";
  ctx.beginPath();
  ctx.moveTo(x - size, y);
  ctx.lineTo(x + size, y);
  ctx.moveTo(x, y - size);
  ctx.lineTo(x, y + size);
  for (const [color, width] of [["#fff", size / 2.2], ["#111", size / 5]] as const) {
    ctx.strokeStyle = color;
    ctx.lineWidth = width;
    ctx.stroke();
  }
}

/** Preview add-on for embroidery files, see previews.ts. */
export const embroidery: PreviewAddon = {
  matches: (name) => DESIGN_EXTENSION.test(name),
  async open(name, blob) {
    const design = readDesign(name, await blob.arrayBuffer());
    if (!design) return null;
    const { width, height } = measure(design);
    return {
      draw: (canvas, options) => drawDesign(canvas, design, options),
      stitches: design.stitches,
      facts: [
        ["Design size", `${(width / 10).toFixed(1)} × ${(height / 10).toFixed(1)} mm`],
        ["Stitches", design.stitches.toLocaleString("en")],
        ["Thread colours", String(design.blocks.length)],
      ],
      colors: design.blocks.map((block) => block.color),
    };
  },
};
