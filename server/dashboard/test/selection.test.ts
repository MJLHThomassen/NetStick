import assert from "node:assert/strict";
import { test } from "node:test";
import { overview, placeOnStick, toggle } from "../src/lib/selection.ts";
import { type Place, Tree } from "../src/lib/tree.ts";
import type { Selection } from "../../src/types.ts";

// Christmas (1) has star (1) and the folders Trees (2) with tree1 (2) and tree2 (3), and Snow (3) with flake (4).
// The root has loose (5) and other (6). Empty (4) has no files.
const folder = (id: number, name: string, parentId: number | null = null) => ({ id, name, parentId });
const file = (id: number, name: string, folderId: number | null = null) => ({ id, name, folderId, size: 1, sha256: "", updatedAt: 0 });
const tree = new Tree(
  [folder(1, "Christmas"), folder(2, "Trees", 1), folder(3, "Snow", 1), folder(4, "Empty")],
  [file(1, "star", 1), file(2, "tree1", 2), file(3, "tree2", 2), file(4, "flake", 3), file(5, "loose"), file(6, "other")],
);
const nothing: Selection = { root: false, folderIds: [], fileIds: [] };
const folderPlace = (id: number): Place => ({ kind: "folder", id });
const filePlace = (id: number): Place => ({ kind: "file", id });

/** A stick that keeps the result of each change. */
class TestStick {
  mirror: boolean;
  list = nothing;
  message: string | null = null;

  constructor(mirror: boolean) {
    this.mirror = mirror;
  }

  get stick() {
    return this.mirror ? { ...nothing, mirror: true, leftOut: this.list } : { ...this.list, mirror: false, leftOut: nothing };
  }

  toggle(place: Place): this {
    ({ list: this.list, message: this.message } = toggle(tree, this.stick, place));
    return this;
  }

  /** The ids of the files on the stick. */
  get files(): number[] {
    return [...overview(tree, this.stick).files].sort();
  }

  check(id: number): string {
    return overview(tree, this.stick).folders.get(id)!.check;
  }
}

test("choose files and folders for a stick", () => {
  const stick = new TestStick(false);
  assert.deepEqual(stick.files, []);
  stick.toggle(filePlace(2));
  assert.deepEqual([stick.check(1), stick.check(2), stick.check(3)], ["mixed", "mixed", "false"]);
  stick.toggle(folderPlace(1));
  assert.deepEqual(stick.list, { root: false, folderIds: [1], fileIds: [] }, "the folder replaces the file in it");
  assert.deepEqual(stick.files, [1, 2, 3, 4]);

  stick.toggle(filePlace(2));
  assert.equal(stick.message, "New files in Christmas are not added automatically anymore");
  assert.deepEqual(stick.files, [1, 3, 4]);
  assert.deepEqual([stick.check(1), stick.check(2), stick.check(3)], ["mixed", "mixed", "true"]);
  stick.toggle(folderPlace(3));
  assert.deepEqual(stick.files, [1, 3]);

  stick.toggle({ kind: "root" }).toggle(filePlace(5));
  assert.equal(stick.message, "New files in Root are not added automatically anymore");
  assert.deepEqual(stick.files, [1, 3, 6]);
  assert.equal(overview(tree, stick.stick).root.check, "mixed");
});

test("leave files and folders out of the mirror", () => {
  const stick = new TestStick(true);
  assert.deepEqual(stick.files, [1, 2, 3, 4, 5, 6]);
  assert.deepEqual([stick.check(1), stick.check(4)], ["true", "true"]);

  stick.toggle(filePlace(2));
  assert.deepEqual(stick.list.fileIds, [2]);
  assert.equal(stick.message, null, "new files are still added");
  assert.deepEqual([stick.check(1), stick.check(2), stick.check(3)], ["mixed", "mixed", "true"]);
  stick.toggle(folderPlace(1));
  assert.deepEqual(stick.list, nothing, "a click on a dash puts everything back");

  stick.toggle(folderPlace(1));
  assert.deepEqual([stick.files, stick.check(1), stick.check(2)], [[5, 6], "false", "false"]);
  stick.toggle(filePlace(2));
  assert.equal(stick.message, "New files in Christmas are added automatically again");
  assert.deepEqual(stick.files, [2, 5, 6]);
  assert.deepEqual([stick.check(1), stick.check(2), stick.check(3)], ["mixed", "mixed", "false"]);

  stick.toggle({ kind: "root" });
  assert.deepEqual(stick.files, [2]);
  stick.toggle(filePlace(6));
  assert.deepEqual(stick.files, [2, 6]);
});

test("tell through which folder an item is on a stick", () => {
  const chosen = new TestStick(false).toggle(folderPlace(1)).stick;
  assert.deepEqual(placeOnStick(tree, chosen, filePlace(2)), { on: true, through: "Christmas" });
  assert.deepEqual(placeOnStick(tree, chosen, folderPlace(1)), { on: true, through: null });
  assert.deepEqual(placeOnStick(tree, chosen, filePlace(5)), { on: false, through: null });
  const mirror = new TestStick(true).toggle(folderPlace(1)).stick;
  assert.deepEqual(placeOnStick(tree, mirror, filePlace(2)), { on: false, through: "Christmas" });
  assert.deepEqual(placeOnStick(tree, mirror, filePlace(5)), { on: true, through: null });
  assert.deepEqual(placeOnStick(tree, mirror, { kind: "root" }), { on: true, through: null });
});
