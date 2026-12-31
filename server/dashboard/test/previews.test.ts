import assert from "node:assert/strict";
import { test } from "node:test";
import { mediaOf } from "../../src/media-types.ts";

test("find out how the browser can open a file", () => {
  assert.deepEqual(mediaOf("Song.MP3"), { kind: "audio", type: "audio/mpeg" });
  assert.equal(mediaOf("clip.mov")?.kind, "video");
  assert.equal(mediaOf("page.html")?.kind, "page");
  assert.equal(mediaOf("notes.txt"), null);
  assert.equal(mediaOf("constructor"), null);
});
