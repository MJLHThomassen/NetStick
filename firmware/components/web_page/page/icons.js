// The icons, from the design system "NetStick web".

// Solid icons show a thing or a state. White is visible and black is a hole.
const SOLID = {
  server: `<rect x="5" y="4.5" width="30" height="9" rx="2.5" fill="#fff"/><circle cx="11" cy="9" r="1.9" fill="#000"/><rect x="18" y="7.8" width="13" height="2.4" rx="1" fill="#000"/><rect x="5" y="15.5" width="30" height="9" rx="2.5" fill="#fff"/><circle cx="11" cy="20" r="1.9" fill="#000"/><rect x="18" y="18.8" width="13" height="2.4" rx="1" fill="#000"/><rect x="5" y="26.5" width="30" height="9" rx="2.5" fill="#fff"/><circle cx="11" cy="31" r="1.9" fill="#000"/><rect x="18" y="29.8" width="13" height="2.4" rx="1" fill="#000"/>`,
  usb: `<path d="M13 2.5H27V13H13Z" fill="#fff"/><rect x="16" y="5.8" width="2.8" height="3.6" fill="#000"/><rect x="21.2" y="5.8" width="2.8" height="3.6" fill="#000"/><path d="M9.5 15H30.5V34A3.5 3.5 0 0 1 27 37.5H13A3.5 3.5 0 0 1 9.5 34Z" fill="#fff"/><circle cx="20" cy="31.5" r="2.4" fill="#000"/>`,
  wifi: `<circle cx="20" cy="33.5" r="3.9" fill="#fff"/><path d="M12.71 27.45A10.5 10.5 0 0 1 27.29 27.45" fill="none" stroke="#fff" stroke-width="5"/><path d="M6.8 21.33A19 19 0 0 1 33.2 21.33" fill="none" stroke="#fff" stroke-width="5"/><path d="M0.9 15.22A27.5 27.5 0 0 1 39.1 15.22" fill="none" stroke="#fff" stroke-width="5"/>`,
  screen: `<rect x="2" y="8" width="36" height="24" fill="#fff"/><rect x="6" y="12" width="28" height="12" fill="#000"/><rect x="6" y="26.5" width="16" height="2.5" fill="#000"/>`,
  "sd-card": `<path d="M7 3L24 3L33 12L33 37L7 37Z" fill="#fff"/><rect x="11" y="7" width="2.6" height="7" rx="0.8" fill="#000"/><rect x="15.6" y="7" width="2.6" height="7" rx="0.8" fill="#000"/><rect x="20.2" y="7" width="2.6" height="7" rx="0.8" fill="#000"/>`,
  folder: `<rect x="4" y="7" width="16" height="10" rx="3" fill="#fff"/><rect x="4" y="11" width="32" height="23" rx="3" fill="#fff"/>`,
  file: `<path d="M8 3L24 3L33 12L33 37L8 37Z" fill="#fff"/><path d="M24 4L24 12L32 12" fill="none" stroke="#000" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>`,
  sync: `<path d="M8.02 15.64A12.75 12.75 0 0 1 31.56 14.61" fill="none" stroke="#fff" stroke-width="4.5"/><path d="M31.98 24.36A12.75 12.75 0 0 1 8.44 25.39" fill="none" stroke="#fff" stroke-width="4.5"/><path d="M34 5L34 14L25 14" fill="none" stroke="#fff" stroke-width="4.5" stroke-linecap="round" stroke-linejoin="round"/><path d="M6 35L6 26L15 26" fill="none" stroke="#fff" stroke-width="4.5" stroke-linecap="round" stroke-linejoin="round"/>`,
  hourglass: `<path d="M8 4L32 4" fill="none" stroke="#fff" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/><path d="M8 36L32 36" fill="none" stroke="#fff" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/><path d="M11 8L29 8L20 21Z" fill="#fff"/><path d="M20 19L30 33L10 33Z" fill="#fff"/>`,
  lock: `<path d="M12.5 18V12.5a7.5 7.5 0 0 1 15 0V18" fill="none" stroke="#fff" stroke-width="4.5"/><rect x="7" y="17" width="26" height="19" fill="#fff"/><circle cx="20" cy="25" r="2.8" fill="#000"/><rect x="18.6" y="25" width="2.8" height="6" fill="#000"/>`,
  check: `<path d="M6 21L16 31L35 10" fill="none" stroke="#fff" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"/>`,
  warning: `<circle cx="20" cy="20" r="18" fill="#fff"/><path d="M20 11L20 21" fill="none" stroke="#000" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/><circle cx="20" cy="29" r="3" fill="#000"/>`,
  cross: `<circle cx="20" cy="20" r="16" fill="#fff"/><path d="M13.3 13.3L26.7 26.7" fill="none" stroke="#000" stroke-width="5.1" stroke-linecap="round" stroke-linejoin="round"/><path d="M26.7 13.3L13.3 26.7" fill="none" stroke="#000" stroke-width="5.1" stroke-linecap="round" stroke-linejoin="round"/>`,
};

// Line icons are for actions on a button.
const LINES = {
  rename: "M4 20h4L19 9l-4-4L4 16zM13 7l4 4",
  move: "M3 18V6a1 1 0 0 1 1-1h5l2 2h8a1 1 0 0 1 1 1v3M3 18a1 1 0 0 0 1 1h6M13 17h8M18 14l3 3-3 3",
  delete: "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v5M14 11v5",
  save: "M5 12l5 5 9-10",
  cancel: "M6 6l12 12M18 6L6 18",
  send: "M4 14h16v6H4zM8 17h.01M12 10V2M8 6l4-4 4 4",
  download: "M12 4v12M7 11l5 5 5-5M4 20h16",
  external: "M10 5H5v14h14v-5M14 4h6v6M20 4l-9 9",
  moon: "M20 14.5A8.5 8.5 0 0 1 9.5 4a8.5 8.5 0 1 0 10.5 10.5z",
  sun: "M12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8zM12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9l2.1 2.1M17 17l2.1 2.1M4.9 19.1L7 17M17 7l2.1-2.1",
  device: "M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zM12 3v18M12 7.5h7.5M12 12h9M12 16.5h7.5",
  upload: "M12 16V4M7 9l5-5 5 5M4 20h16",
  "arrow-up": "M12 20V4M6 10l6-6 6 6",
  "arrow-down": "M12 4v16M6 14l6 6 6-6",
  left: "M15 5l-7 7 7 7",
  right: "M9 5l7 7-7 7",
  down: "M5 9l7 7 7-7",
  plus: "M12 5v14M5 12h14",
  minus: "M5 12h14",
  menu: "M4 6h16M4 12h16M4 18h16",
  play: "M8 5v14l11-7z",
  pause: "M9 5v14M15 5v14",
};

let count = 0; // every mask needs its own id

/** @returns An SVG icon in the color of the text around it */
export function icon(name, size = 20) {
  const box = document.createElement("div");
  if (LINES[name]) {
    box.innerHTML = `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="${LINES[name]}"/></svg>`;
  } else {
    const id = "icon-" + ++count;
    box.innerHTML = `<svg viewBox="0 0 40 40"><mask id="${id}" maskUnits="userSpaceOnUse" x="0" y="0" width="40" height="40">${SOLID[name]}</mask><path fill="currentColor" mask="url(#${id})" d="M0 0h40v40H0z"/></svg>`;
  }
  const svg = box.firstChild;
  for (const [key, value] of Object.entries({ width: size, height: size, "aria-hidden": true })) svg.setAttribute(key, value);
  return svg;
}

/**
 * Make the Wi-Fi icon.
 * @param arcs How many arcs are bright, from 1 (weak) to 3 (good)
 */
export function wifiIcon(arcs, size) {
  const svg = icon("wifi", size);
  svg.querySelectorAll("mask path").forEach((arc, i) => i >= arcs && arc.setAttribute("opacity", 0.3));
  return svg;
}
