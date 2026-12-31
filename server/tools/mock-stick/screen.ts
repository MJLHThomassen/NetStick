// Draws the screen of the mock stick, with the code of the real one. See screen/mock_screen.c.
import qrcode from "qrcode-generator";
import type { ScreenSettings } from "../../src/types.ts";

/** The pages of the screen, in the order of screen_page_t. */
const PAGES = ["problem", "links", "wifi", "setup", "server", "space", "file", "open", "name", "firmware"];
/** The states of the sync, in the order of sync_state_t. */
export const SYNC_STATES = ["not_paired", "pairing", "no_answer", "removed", "connecting", "offline", "waiting", "updating", "failed", "ok", "alone"] as const;
export type SyncState = (typeof SYNC_STATES)[number];

/** What the stick is doing with new firmware, in the order of firmware_state_t in mock_screen.c. */
const FIRMWARE_STATES = ["none", "available", "starting", "copying", "waiting", "installing"] as const;
export type FirmwareState = (typeof FIRMWARE_STATES)[number];

const PIXEL_BYTES = 160 * 80 * 2;
const INPUT_SIZE = 4096;
/** The largest QR code that fits on the screen. */
const MAX_QR_BLOCKS = 33;

/** Everything that the screen can show. */
export interface ScreenState {
  settings: ScreenSettings;
  signal: number;
  wifi: string;
  hostname: string;
  ip: string;
  sync: SyncState;
  server: string;
  name: string;
  secondsSinceSync: number;
  conflict: string;
  isUpdating: boolean;
  isFull: boolean;
  totalBytes: number;
  freeBytes: number;
  downloaded: number;
  toDownload: number;
  fileCount: number;
  newestFile: { name: string; folder: string; date: string };
  firmware: { state: FirmwareState; version: string };
}

interface Exports {
  memory: WebAssembly.Memory;
  _initialize(): void;
  start(): void;
  get_input(): number;
  set_reset_countdown(seconds: number): void;
  show_access(seconds: number): void;
  draw(time: number): number;
  draw_preview(page: number, isUpright: boolean): number;
}

/** Write the state as lines. screen_state_read() in mock_screen.c has the same order. */
function makeInput(state: ScreenState): string {
  const { settings, newestFile } = state;
  const hidden = settings.hidden.reduce((bits, page) => bits | (1 << PAGES.indexOf(page)), 0);
  return [
    `${settings.turn} ${settings.seconds} ${hidden.toString(16)}`,
    state.signal,
    state.wifi,
    state.hostname,
    state.ip,
    SYNC_STATES.indexOf(state.sync),
    state.server.replace(/^https?:\/\//, ""),
    state.name,
    state.secondsSinceSync,
    state.conflict,
    Number(state.isUpdating),
    Number(state.isFull),
    state.totalBytes,
    state.freeBytes,
    state.downloaded,
    state.toDownload,
    state.fileCount,
    newestFile.name,
    newestFile.folder,
    newestFile.date,
    FIRMWARE_STATES.indexOf(state.firmware.state),
    state.firmware.version,
  ]
    .map((value) => String(value).replaceAll("\n", " ").slice(0, 300))
    .join("\n");
}

export class MockScreen {
  #exports: Exports;
  #startedAt = Date.now();

  constructor(program: Uint8Array<ArrayBuffer>) {
    const memory = () => new Uint8Array(this.#exports.memory.buffer);
    const makeQr = (textAt: number, blocksAt: number): number => {
      const bytes = memory();
      const code = qrcode(0, "L");
      code.addData(Buffer.from(bytes.subarray(textAt, bytes.indexOf(0, textAt))).toString("utf8"));
      code.make();
      const size = code.getModuleCount();
      if (size > MAX_QR_BLOCKS) return 0;
      for (let i = 0; i < size * size; i++) bytes[blocksAt + i] = Number(code.isDark(Math.floor(i / size), i % size));
      return size;
    };
    const notUsed = () => 0;
    const instance = new WebAssembly.Instance(new WebAssembly.Module(program), {
      mock: { make_qr: makeQr },
      wasi_snapshot_preview1: { fd_close: notUsed, fd_seek: notUsed, fd_write: notUsed },
    });
    this.#exports = instance.exports as unknown as Exports;
    this.#exports._initialize();
    this.#exports.start();
  }

  #read(address: number): Buffer {
    return Buffer.from(this.#exports.memory.buffer.slice(address, address + PIXEL_BYTES));
  }

  #send(state: ScreenState): void {
    const input = new Uint8Array(this.#exports.memory.buffer, this.#exports.get_input(), INPUT_SIZE);
    const { written } = new TextEncoder().encodeInto(makeInput(state), input.subarray(0, INPUT_SIZE - 1));
    input[written] = 0;
  }

  setResetCountdown(seconds: number): void {
    this.#exports.set_reset_countdown(seconds);
  }

  showAccess(seconds: number): void {
    this.#exports.show_access(seconds);
  }

  /**
   * Draw what the screen shows now.
   * @returns 160 x 80 or 80 x 160 pixels. Every pixel has 5 bits red, 6 bits green and 5 bits blue
   */
  draw(state: ScreenState): Buffer {
    this.#send(state);
    return this.#read(this.#exports.draw(Date.now() - this.#startedAt));
  }

  /**
   * Draw one page.
   * @returns The pixels, or null if the page has nothing to show now
   */
  drawPreview(page: string, isUpright: boolean, state: ScreenState): Buffer | null {
    this.#send(state);
    const address = this.#exports.draw_preview(PAGES.indexOf(page), isUpright);
    return address ? this.#read(address) : null;
  }
}
