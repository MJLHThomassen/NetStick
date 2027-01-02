// The order of files and folders in the library.
import { computed, shallowRef } from "vue";
import type { Folder, LibraryFile, OwnFile } from "../../../src/types.ts";
import { tree } from "../store.ts";
import { formatBytes } from "./format.ts";

export type SortField = "name" | "date" | "size";
export interface Sort {
  field: SortField;
  /** False for Z to A, newest first and largest first. */
  ascending: boolean;
}

export const SORTS: { field: SortField; label: string; up: string; down: string }[] = [
  { field: "name", label: "Name", up: "A to Z", down: "Z to A" },
  { field: "date", label: "Date", up: "Oldest first", down: "Newest first" },
  { field: "size", label: "Size", up: "Smallest first", down: "Largest first" },
];

const KEY = "netstick-sort";

function savedSort(): Sort {
  const [name, direction] = (localStorage.getItem(KEY) ?? "").split(" ");
  const field = SORTS.find((one) => one.field === name)?.field ?? "name";
  return { field, ascending: direction !== "down" };
}

/** The chosen order. This is saved in the browser. */
export const sort = shallowRef<Sort>(savedSort());

function setSort(next: Sort): void {
  sort.value = next;
  localStorage.setItem(KEY, `${next.field} ${next.ascending ? "up" : "down"}`);
}

/** Turn the order around. */
export const turnSort = (): void => setSort({ ...sort.value, ascending: !sort.value.ascending });

/** Sort by name, date or size. Choosing the same one again turns the order around. */
export function sortBy(field: SortField): void {
  if (field === sort.value.field) turnSort();
  else setSort({ field, ascending: field === "name" });
}

interface Total {
  size: number;
  /** The date of the newest file. 0 for an empty folder. */
  date: number;
}

/** The size and date of each folder, with everything inside it. */
const totals = computed(() => {
  const all = new Map<number, Total>(tree.value.folders.map((folder) => [folder.id, { size: 0, date: 0 }]));
  for (const file of tree.value.files) {
    for (const folder of tree.value.pathTo(file.folderId)) {
      const total = all.get(folder.id)!;
      total.size += file.size;
      total.date = Math.max(total.date, file.updatedAt);
    }
  }
  return all;
});

const totalOf = (item: Folder | LibraryFile): Total =>
  "size" in item ? { size: item.size, date: item.updatedAt } : totals.value.get(item.id)!;

/** Sort files or folders in the chosen order. They must be sorted by name already. */
export function sorted<T extends Folder | LibraryFile>(items: T[]): T[] {
  const { field, ascending } = sort.value;
  if (field === "name") return ascending ? items : items.toReversed();
  const direction = ascending ? 1 : -1;
  return items.toSorted((a, b) => direction * (totalOf(a)[field] - totalOf(b)[field]));
}

/** Sort files that are only on a stick. We don't know their date, so then they are sorted by name. */
export function sortOwnFiles<T extends OwnFile>(files: T[]): T[] {
  const { field, ascending } = sort.value;
  const direction = ascending || field === "date" ? 1 : -1;
  return files.toSorted((a, b) => direction * (field === "size" ? a.size - b.size : a.path.localeCompare(b.path)));
}

/**
 * Get the text that explains the place of an item in the order: its date or its size.
 * @returns The text, or an empty text if the items are sorted by name or a folder is empty
 */
export function sortText(item: Folder | LibraryFile): string {
  const { field } = sort.value;
  const { size, date } = totalOf(item);
  if (field === "name" || !date) return "";
  return field === "size" ? formatBytes(size) : new Date(date).toLocaleDateString(undefined, { dateStyle: "medium" });
}
