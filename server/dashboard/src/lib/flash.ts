// Puts firmware on a board over USB, with esptool-js.

/** USB makers of the boards: Espressif itself, and the USB chips that some boards have. */
const MAKERS = [0x303a, 0x10c4, 0x1a86, 0x0403];
const ESPRESSIF = 0x303a;

/** What the dashboard puts on a new stick, next to the firmware. */
export interface FlashedServer {
  server: string;
  /** The server's own certificate, or an empty text. */
  certificate: string;
  code: string;
  name: string;
}

/** The Wi-Fi network for a new stick. The name is empty if the user chooses it later. */
export interface FlashedWifi {
  wifiName: string;
  wifiPassword: string;
}

/** What a user can do if flashing fails. */
export class FlashError extends Error {}

/** Check if this browser can use USB devices, now or on a secure page. */
export function hasUsb(): boolean {
  if ("serial" in navigator) return true;
  // Browsers hide it on a page that isn't secure, so look at the name of the browser.
  const { userAgent } = navigator;
  return !isSecureContext && /Chrome|Firefox/.test(userAgent) && !/Mobile|Android|Tablet/.test(userAgent);
}

/**
 * Let the user choose a board. Call this right after a click, or the browser refuses it.
 * @returns The board, or null if the user chose none
 */
export async function chooseBoard(): Promise<SerialPort | null> {
  try {
    return await navigator.serial.requestPort({ filters: MAKERS.map((usbVendorId) => ({ usbVendorId })) });
  } catch (error) {
    if ((error as Error).name === "NotFoundError") return null;
    throw error;
  }
}

/** The partition "server" in firmware/partitions_*.csv. */
const SERVER_START = 0xb000;
const SERVER_SIZE = 0x1000;

/** Add the server and the Wi-Fi to the firmware, so the stick connects by itself. */
export function addSettings(firmware: Uint8Array, settings: FlashedServer & FlashedWifi): void {
  const text = new TextEncoder().encode(JSON.stringify(settings));
  // This part of the firmware is empty. Flash memory is 0xff when it's empty.
  const place = firmware.subarray(SERVER_START, SERVER_START + SERVER_SIZE);
  if (text.length > SERVER_SIZE || place.some((byte) => byte !== 0xff)) throw new FlashError("This firmware can't be set up from here. Only install the firmware.");
  place.set(text);
}

/**
 * Put firmware on a board. The settings and files of the stick are after the firmware, so they stay.
 * @param flashMb The flash memory that the firmware needs, in MB
 * @param onProgress Gets how much is done, from 0 to 1
 * @returns The name of the Wi-Fi network that the stick makes for the setup
 */
export async function flash(port: SerialPort, firmware: Uint8Array, flashMb: number, onProgress: (part: number) => void): Promise<string> {
  // Every image for an ESP32 starts with this byte.
  if (firmware[0] !== 0xe9) throw new FlashError("The firmware arrived damaged. Try again.");
  const { ESPLoader, Transport } = await import("esptool-js");
  const transport = new Transport(port);
  try {
    // The speed only matters for boards with a separate USB chip.
    const baudrate = port.getInfo().usbVendorId === ESPRESSIF ? 115_200 : 460_800;
    const loader = new ESPLoader({ transport, baudrate, romBaudrate: 115_200 });
    try {
      await loader.main();
    } catch (error) {
      console.warn("Can't connect to the board", error);
      throw new FlashError("The board doesn't answer. Unplug it, hold the BOOT button while you plug it in, and try again.");
    }
    if (loader.chip.CHIP_NAME !== "ESP32-S3") {
      throw new FlashError(`This board has an ${loader.chip.CHIP_NAME}. NetStick only works on an ESP32-S3.`);
    }
    const size = await loader.detectFlashSize();
    if (size && parseInt(size) * (size.endsWith("KB") ? 1 / 1024 : 1) < flashMb) {
      throw new FlashError(`This board has ${size} of memory, and this firmware needs ${flashMb} MB. Choose another board in the list.`);
    }
    // The stick makes the name in the same way, see firmware/components/network/network_names.c.
    const address = (await loader.chip.readMac(loader)).replaceAll(":", "").toUpperCase();
    await loader.writeFlash({
      fileArray: [{ data: firmware, address: 0 }],
      flashMode: "keep",
      flashFreq: "keep",
      flashSize: "keep",
      eraseAll: false,
      compress: true,
      reportProgress: (_file, written, total) => onProgress(written / total),
    });
    return `NetStick-${address.slice(-4)}`;
  } catch (error) {
    if (error instanceof FlashError) throw error;
    console.warn("Can't write the firmware", error);
    throw new FlashError("The connection with the board was lost. Unplug it, hold the BOOT button while you plug it in, and try again.");
  } finally {
    // This fails if the board is unplugged already.
    await transport.disconnect().catch(() => {});
  }
}
