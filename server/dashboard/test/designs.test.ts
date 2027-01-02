import assert from "node:assert/strict";
import { test } from "node:test";
import { DESIGN_EXTENSION, getDesignFacts, readDesign } from "../../../firmware/components/web_page/page/designs.js";

const facts = (name: string, bytes: number[] | Buffer) => {
  const design = readDesign(name, new Uint8Array(bytes).buffer);
  return design && Object.fromEntries(getDesignFacts(design));
};

test("read an EXP file", () => {
  // 10 mm to the right, change colour, 5 mm up.
  assert.deepEqual(facts("a.exp", [100, 0, 0x80, 0x01, 0, 0, 0, 50]), {
    "Design size": "10.0 × 5.0 mm", Stitches: "2", "Thread colours": "2",
  });
});

test("read a DST file", () => {
  // 81 + 27 + 9 + 3 + 1 = 121, the longest stitch in DST.
  const stitch = [0x01 | 0x04, 0x01 | 0x04, 0x03 | 0x04];
  assert.deepEqual(facts("a.DST", Buffer.concat([Buffer.alloc(512), Buffer.from([...stitch, 0, 0, 0xf3])])), {
    "Design size": "12.1 × 0.0 mm", Stitches: "1", "Thread colours": "1",
  });
});

test("damaged files don't throw", () => {
  for (const name of ["a.pes", "a.pec", "a.jef", "a.dst", "a.exp"]) {
    assert.equal(facts(name, []), null, name);
    facts(name, Buffer.alloc(700, 0xff));
  }
  assert.equal(DESIGN_EXTENSION.test("photo.png"), false);
});
