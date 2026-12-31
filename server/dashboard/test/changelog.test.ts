import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";

const read = (path: string) => readFileSync(new URL(path, import.meta.url), "utf8");

test("the changelog starts with this version", () => {
  const { version } = JSON.parse(read("../../package.json")) as { version: string };
  assert.equal(/^## (.*)$/m.exec(read("../../CHANGELOG.md"))![1], version);
});
