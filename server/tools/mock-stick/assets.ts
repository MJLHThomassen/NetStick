// The files that the mock stick needs. build.ts puts them in the download, instead of this module.
import { existsSync, readFileSync, readdirSync } from "node:fs";
import { fileURLToPath } from "node:url";

export interface Assets {
  /** The page of the real stick, like "/app.js", and the changelog of the firmware. */
  page: Record<string, Buffer>;
  /** The page with the picture of the stick. */
  window: Buffer;
  /** The screen as WebAssembly, or null if it isn't built. */
  screen: Buffer | null;
}

const CHANGELOG = new URL("../../../firmware/CHANGELOG.md", import.meta.url);
const PAGE = fileURLToPath(new URL("../../../firmware/components/web_page/page/", import.meta.url));
export const SCREEN = fileURLToPath(new URL("../../dist-mock/screen.wasm", import.meta.url));

export function loadAssets(): Assets {
  const names = readdirSync(PAGE, { recursive: true, encoding: "utf8" }).filter((name) => /\.\w+$/.test(name));
  return {
    page: {
      ...Object.fromEntries(names.map((name) => [`/${name.replaceAll("\\", "/")}`, readFileSync(PAGE + name)])),
      "/changelog.md": readFileSync(CHANGELOG),
    },
    window: readFileSync(new URL("window.html", import.meta.url)),
    screen: existsSync(SCREEN) ? readFileSync(SCREEN) : null,
  };
}
