import { computed } from "vue";
import { sticks } from "../store.ts";
import { isNarrow } from "./narrow.ts";

const MAX_BUTTONS = 4;
/** True if a menu shows the sticks, because there is no room for a button for each stick. */
export const usesStickMenu = computed(() => sticks.value.length > 0 && (isNarrow.value || sticks.value.length > MAX_BUTTONS));
