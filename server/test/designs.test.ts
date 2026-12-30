import assert from "node:assert/strict";
import { test } from "node:test";
// @ts-expect-error This is a JavaScript file without types.
import { embroidery } from "../public/designs.js";

const facts = async (name: string, bytes: number[] | Buffer) => {
  const preview = await embroidery.open(name, new Blob([new Uint8Array(bytes)]));
  return preview && Object.fromEntries(preview.facts);
};

test("EXP: stitches, a colour change and a size", async () => {
  // 10 mm to the right, change colour, 5 mm up.
  assert.deepEqual(await facts("a.exp", [100, 0, 0x80, 0x01, 0, 0, 0, 50]), {
    "Design size": "10.0 × 5.0 mm", Stitches: "2", "Thread colours": "2",
  });
});

test("DST: the balanced ternary steps add up", async () => {
  // 81 + 27 + 9 + 3 + 1 = 121, the longest stitch in DST.
  const stitch = [0x01 | 0x04, 0x01 | 0x04, 0x03 | 0x04];
  assert.deepEqual(await facts("a.DST", Buffer.concat([Buffer.alloc(512), Buffer.from([...stitch, 0, 0, 0xf3])])), {
    "Design size": "12.1 × 0.0 mm", Stitches: "1", "Thread colours": "1",
  });
});

test("damaged and foreign files don't break the preview", async () => {
  for (const name of ["a.pes", "a.pec", "a.jef", "a.dst", "a.exp"]) {
    assert.equal(await facts(name, []), null, name);
    await facts(name, Buffer.alloc(700, 0xff));
  }
  assert.equal(embroidery.matches("photo.png"), false);
});
