// A pretend GitHub with firmware releases.
import { createHash } from "node:crypto";
import { type Server, createServer } from "node:http";
import type { AddressInfo } from "node:net";
import { isNewer } from "../src/versions.ts";

const sha256 = (data: Buffer): string => createHash("sha256").update(data).digest("hex");

/**
 * Start a server with releases.
 * @param versions The release notes, by version
 * @returns The address of the list, and the firmware of a version
 */
export async function startReleases(versions: Record<string, string>, board = "t_dongle_s3", size = 300_000, port = 0) {
  // Firmware for an ESP32 starts with this byte.
  const firmwareOf = (version: string) => Buffer.concat([Buffer.from([0xe9]), Buffer.alloc(size - 1, version)]);
  let isDown = false;
  let origin = "";
  const server: Server = createServer((request, response) => {
    // The server uses the list, and sticks use the addresses of a release.
    const newest = Object.keys(versions).sort((a, b) => (isNewer(a, b) ? -1 : 1))[0];
    const path = request.url!.replace("/latest/download", `/${newest}`).replace("/download/firmware-v", "/");
    const [, version, file = ""] = path.split("/");
    if (isDown) return response.writeHead(503).end();
    if (!version) {
      const releases = Object.entries(versions).map(([version, body]) => ({
        tag_name: `firmware-v${version}`, draft: false, prerelease: false, body, html_url: `${origin}/${version}`,
        assets: ["firmware.json", `netstick-${board}-update.bin`, `netstick-${board}.bin`, "netstick-generic_8mb.bin"].map((name) => ({ name, browser_download_url: `${origin}/${version}/${name}` })),
      }));
      return response.end(JSON.stringify([{ tag_name: "v9.9.9", assets: [] }, ...releases]));
    }
    const data = firmwareOf(version);
    if (file.endsWith(".bin")) return response.end(data);
    const notes = Object.entries(versions).map(([version, text]) => ({ version, text })).sort((a, b) => (isNewer(a.version, b.version) ? -1 : 1));
    const build = { file: `netstick-${board}-update.bin`, size, sha256: sha256(data), signature: "c2lnbmVk" };
    return response.end(JSON.stringify({ version, boards: { [board]: build }, notes }));
  });
  await new Promise<void>((resolve) => server.listen(port, "127.0.0.1", resolve));
  origin = `http://127.0.0.1:${(server.address() as AddressInfo).port}`;
  return { url: `${origin}/`, firmwareOf, setDown: (value: boolean) => (isDown = value), close: () => void server.close() };
}
