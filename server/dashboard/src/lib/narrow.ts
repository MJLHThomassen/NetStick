// Tells if the page is as narrow as a phone. The styles use the same width.
import { readonly, shallowRef } from "vue";

const query = matchMedia("(max-width: 560px)");
const matches = shallowRef(query.matches);
query.addEventListener("change", () => (matches.value = query.matches));

export const isNarrow = readonly(matches);
