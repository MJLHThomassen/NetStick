// Makes the mock stick for the dashboard: one file that runs with only Node.js.
import { mkdirSync, writeFileSync } from "node:fs";
import { dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { gzipSync } from "node:zlib";
import { build } from "vite";
import { loadAssets, SCREEN } from "./assets.ts";
import { buildScreen } from "./build-screen.ts";

const pack = (data: Uint8Array): string => gzipSync(data, { level: 9 }).toString("base64");

/** Make a module with all files in it, to use instead of assets.ts. */
function packAssets(): string {
  const { page, window, screen } = loadAssets();
  const packed = { page: Object.entries(page).map(([name, data]) => [name, pack(data)]), window: pack(window), screen: pack(screen!) };
  return `import { gunzipSync } from "node:zlib";
    const packed = ${JSON.stringify(packed)};
    const unpack = (text) => gunzipSync(Buffer.from(text, "base64"));
    export const loadAssets = () => ({
      page: Object.fromEntries(packed.page.map(([name, text]) => [name, unpack(text)])),
      window: unpack(packed.window),
      screen: unpack(packed.screen),
    });`;
}

mkdirSync(dirname(SCREEN), { recursive: true });
writeFileSync(SCREEN, await buildScreen());
await build({
  configFile: false,
  logLevel: "warn",
  plugins: [
    {
      name: "pack-assets",
      enforce: "pre",
      load: (id) => (id.endsWith("mock-stick/assets.ts") ? packAssets() : null),
    },
  ],
  ssr: { noExternal: true },
  build: {
    ssr: fileURLToPath(new URL("main.ts", import.meta.url)),
    outDir: dirname(SCREEN),
    emptyOutDir: false,
    target: "node20",
    rollupOptions: { output: { entryFileNames: "mock-stick.mjs" } },
  },
});
