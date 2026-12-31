// The ways to show files in the library.
import type { Layout } from "../store.ts";
import type { LineIcon } from "./icons.ts";

export const LAYOUTS: { value: Layout; icon: LineIcon; label: string }[] = [
  { value: "list", icon: "list", label: "List" },
  { value: "icons", icon: "icons", label: "Icons" },
  { value: "large", icon: "large", label: "Large pictures" },
];
