// The color behind embroidery designs. This is saved in the browser.
import { shallowRef } from "vue";

const FABRIC_KEY = "netstick-fabric";
/** The color of natural cotton, so white thread is easy to see. */
export const COTTON = "#dccfb9";
export const fabric = shallowRef(localStorage.getItem(FABRIC_KEY) ?? COTTON);

export function setFabric(color: string): void {
  fabric.value = color;
  if (color === COTTON) localStorage.removeItem(FABRIC_KEY);
  else localStorage.setItem(FABRIC_KEY, color);
}
