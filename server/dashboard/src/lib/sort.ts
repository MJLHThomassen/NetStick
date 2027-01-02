// The order of files and folders in the library.
import { computed, shallowRef } from "vue";
import type { Folder, LibraryFile, OwnFile } from "../../../src/types.ts";
import { tree } from "../store.ts";
import { formatBytes } from "./format.ts";

export type SortField = "name" | "date" | "size";
export interface Sort<Field extends string = SortField> {
  field: Field;
  /** False for Z to A, newest first and largest first. */
  ascending: boolean;
}

interface SortOption<Field extends string> {
  field: Field;
  label: string;
  up: string;
  down: string;
  /** The direction when somebody chooses this option. */
  startsUp?: boolean;
}

/** Make a choice of orders. The chosen order is saved in the browser. */
export function makeSorting<Field extends string>(key: string, options: SortOption<Field>[]) {
  const [name, direction] = (localStorage.getItem(key) ?? "").split(" ");
  const saved = options.find((one) => one.field === name);
  const first = options[0]!;
  const sort = shallowRef<Sort<Field>>(saved ? { field: saved.field, ascending: direction !== "down" } : { field: first.field, ascending: first.startsUp ?? false });

  const setSort = (next: Sort<Field>): void => {
    sort.value = next;
    localStorage.setItem(key, `${next.field} ${next.ascending ? "up" : "down"}`);
  };
  /** Turn the order around. */
  const turnSort = (): void => setSort({ ...sort.value, ascending: !sort.value.ascending });
  /** Choose an order. Choosing the same one again turns the order around. */
  const sortBy = (field: string): void => {
    const option = options.find((one) => one.field === field)!;
    if (field === sort.value.field) turnSort();
    else setSort({ field: option.field, ascending: option.startsUp ?? false });
  };
  return { options, sort, sortBy, turnSort };
}

export type Sorting = ReturnType<typeof makeSorting<string>>;

/** The order of files and folders. */
export const fileSorting = makeSorting<SortField>("netstick-sort", [
  { field: "name", label: "Name", up: "A to Z", down: "Z to A", startsUp: true },
  { field: "date", label: "Date", up: "Oldest first", down: "Newest first" },
  { field: "size", label: "Size", up: "Smallest first", down: "Largest first" },
]);
export const { sort } = fileSorting;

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
