import assert from "node:assert/strict";
import { test } from "node:test";
import { mediaOf } from "../../src/media-types.ts";
import { textFrom } from "../src/lib/previews.ts";

test("find out if a file is text", () => {
  const bytes = (...numbers: number[]) => new Uint8Array(numbers);
  assert.equal(textFrom(new TextEncoder().encode("<b>hé</b>"), false), "<b>hé</b>");
  assert.equal(textFrom(new TextEncoder().encode("abé").slice(0, 3), true), "ab", "the last letter is cut in half");
  assert.equal(textFrom(bytes(0xff, 0xfe, 0x68, 0, 0x69, 0), false), "hi");
  assert.equal(textFrom(bytes(99, 97, 102, 0xe9), false), "café");
  assert.equal(textFrom(bytes(80, 75, 3, 4, 0, 0), false), null);
  assert.equal(textFrom(bytes(0xff, 1, 2, 3), false), null);
});

test("find out how the browser can open a file", () => {
  assert.deepEqual(mediaOf("Song.MP3"), { kind: "audio", type: "audio/mpeg" });
  assert.equal(mediaOf("clip.mov")?.kind, "video");
  assert.equal(mediaOf("page.html"), null);
  assert.equal(mediaOf("constructor"), null);
});
