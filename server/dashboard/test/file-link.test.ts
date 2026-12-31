import assert from "node:assert/strict";
import { test } from "node:test";
import { Tree } from "../../src/tree.ts";
import type { Stick } from "../../src/types.ts";
import { fileFromLink } from "../src/lib/file-link.ts";

const file = (id: number, name: string, folderId: number | null = null) => ({ id, name, folderId, size: 1, sha256: "", updatedAt: 0 });
const tree = new Tree(
  [{ id: 1, name: "Flowers", parentId: null }, { id: 2, name: "50% off", parentId: 1 }],
  [file(1, "Rose.pes", 1), file(2, "a#b.txt", 2), file(3, "loose.pes")],
);
const stick = (hostname: string, basePath: string) => ({ basePath, device: { hostname } as Stick["device"] });
const sticks = [stick("studio", "EMB/Embf"), stick("attic", ""), { basePath: "", device: null }];
const find = (hostname: string, path: string) => fileFromLink(`#file/${hostname}/${encodeURIComponent(path)}`, tree, sticks)?.id;

test("find the file of a link from a stick", () => {
  assert.equal(find("attic", "Flowers/Rose.pes"), 1);
  assert.equal(find("attic", "Flowers/50% off/a#b.txt"), 2);
  assert.equal(find("STUDIO", "emb/embf/flowers/ROSE.pes"), 1, "capitals don't matter");
  assert.equal(find("studio", "EMB/Embf/loose.pes"), 3);
  assert.equal(find("attic", "EMB/Embf/loose.pes"), undefined, "the folder of another stick");
  assert.equal(find("unknown", "loose.pes"), 3);
  assert.equal(find("attic", "Flowers"), undefined);
  assert.equal(fileFromLink("#file/attic", tree, sticks), undefined);
  assert.equal(fileFromLink("#file/attic/%", tree, sticks), undefined);
});
