// The addresses of the server that sticks can use.
import { createSocket } from "node:dgram";
import { HttpError } from "./errors.ts";

/**
 * Check the address that goes on a stick together with the firmware.
 * @returns The address, without a path
 */
export function cleanStickServer(input: unknown): URL {
  const url = typeof input === "string" ? URL.parse(input.trim()) : null;
  if (url?.protocol !== "https:" || url.username || url.pathname !== "/") {
    throw new HttpError(400, "Enter an address that starts with https://, for example https://192.168.1.10:7843");
  }
  if (["localhost", "127.0.0.1", "[::1]"].includes(url.hostname)) {
    throw new HttpError(400, "A stick can't use localhost. Enter the IP address of this computer.");
  }
  if (url.origin.length > 200) throw new HttpError(400, "This address is too long.");
  return url;
}

/**
 * Find the IP address of this computer in the home network.
 * @returns The address, or null if there is no network
 */
export function findLanAddress(): Promise<string | null> {
  return new Promise((resolve) => {
    const socket = createSocket("udp4");
    const finish = (address: string | null) => {
      socket.close();
      resolve(address);
    };
    socket.once("error", () => finish(null));
    // This sends nothing. The system only chooses the network card that it would use.
    socket.connect(53, "192.0.2.1", () => finish(socket.address().address));
  });
}
