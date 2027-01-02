// The color behind embroidery designs. This is saved in the browser, and the styles use it as --cloth.
// The dashboard of the server uses this file too.
const KEY = "netstick-fabric";

/** The color of natural cotton, so white thread is easy to see. */
export const COTTON = "#dccfb9";

let cloth = COTTON;
try { cloth = localStorage.getItem(KEY) || COTTON; } catch {}
document.documentElement.style.setProperty("--cloth", cloth);

/** @returns The color, like "#dccfb9" */
export const getCloth = () => cloth;

/** @param {string} color */
export function setCloth(color) {
  cloth = color;
  document.documentElement.style.setProperty("--cloth", color);
  try {
    if (color === COTTON) localStorage.removeItem(KEY);
    else localStorage.setItem(KEY, color);
  } catch {}
}
