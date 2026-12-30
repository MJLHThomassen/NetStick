import vue from "@vitejs/plugin-vue";
import { defineConfig } from "vite";

export default defineConfig({
  root: "dashboard",
  plugins: [vue()],
  build: { outDir: "../dist", emptyOutDir: true },
  // While developing, the API comes from "npm run dev".
  server: { proxy: { "/api": "http://localhost:8080" } },
});
