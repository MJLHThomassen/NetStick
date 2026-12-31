// Icons of the NetStick web design system.

/** Solid icons for a thing or a state, 40 by 40. White is drawn and black is left open. */
export const SOLID = {
  usb: '<rect x="12" y="3" width="16" height="13" rx="1.5" fill="#fff"/><rect x="15.5" y="7" width="3.2" height="4" rx="0" fill="#000"/><rect x="21.3" y="7" width="3.2" height="4" rx="0" fill="#000"/><rect x="8" y="14" width="24" height="17" rx="4" fill="#fff"/><rect x="17.5" y="30" width="5" height="8" rx="0" fill="#fff"/>',
  folder: '<rect x="4" y="7" width="16" height="10" rx="3" fill="#fff"/><rect x="4" y="11" width="32" height="23" rx="3" fill="#fff"/>',
  file: '<path d="M8 3L24 3L33 12L33 37L8 37Z" fill="#fff"/><path d="M24 4L24 12L32 12" fill="none" stroke="#000" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/>',
  document: '<path d="M8 3L24 3L33 12L33 37L8 37Z" fill="#fff"/><path d="M24 4L24 12L32 12" fill="none" stroke="#000" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"/><rect x="13" y="18" width="15" height="2.4" rx="0.8" fill="#000"/><rect x="13" y="23.6" width="15" height="2.4" rx="0.8" fill="#000"/><rect x="13" y="29.2" width="9" height="2.4" rx="0.8" fill="#000"/>',
  model: '<path d="M20 4L35 12L35 28L20 36L5 28L5 12L20 4" fill="none" stroke="#fff" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/><path d="M5 12L20 20L35 12" fill="none" stroke="#fff" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/><path d="M20 20L20 36" fill="none" stroke="#fff" stroke-width="4" stroke-linecap="round" stroke-linejoin="round"/>',
  music: '<path d="M14 30L14 8L33 4L33 26" fill="none" stroke="#fff" stroke-width="4.4" stroke-linecap="round" stroke-linejoin="round"/><circle cx="10" cy="30" r="5.5" fill="#fff"/><circle cx="29" cy="26" r="5.5" fill="#fff"/>',
  sync: '<path d="M8.02 15.64A12.75 12.75 0 0 1 31.56 14.61" fill="none" stroke="#fff" stroke-width="4.5"/><path d="M31.98 24.36A12.75 12.75 0 0 1 8.44 25.39" fill="none" stroke="#fff" stroke-width="4.5"/><path d="M34 5L34 14L25 14" fill="none" stroke="#fff" stroke-width="4.5" stroke-linecap="round" stroke-linejoin="round"/><path d="M6 35L6 26L15 26" fill="none" stroke="#fff" stroke-width="4.5" stroke-linecap="round" stroke-linejoin="round"/>',
  hourglass: '<path d="M8 4L32 4" fill="none" stroke="#fff" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/><path d="M8 36L32 36" fill="none" stroke="#fff" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/><path d="M11 8L29 8L20 21Z" fill="#fff"/><path d="M20 19L30 33L10 33Z" fill="#fff"/>',
  check: '<path d="M6 21L16 31L35 10" fill="none" stroke="#fff" stroke-width="7" stroke-linecap="round" stroke-linejoin="round"/>',
  warning: '<circle cx="20" cy="20" r="18" fill="#fff"/><path d="M20 11L20 21" fill="none" stroke="#000" stroke-width="5" stroke-linecap="round" stroke-linejoin="round"/><circle cx="20" cy="29" r="3" fill="#000"/>',
  cross: '<circle cx="20" cy="20" r="16" fill="#fff"/><path d="M13.3 13.3L26.7 26.7" fill="none" stroke="#000" stroke-width="5.1" stroke-linecap="round" stroke-linejoin="round"/><path d="M26.7 13.3L13.3 26.7" fill="none" stroke="#000" stroke-width="5.1" stroke-linecap="round" stroke-linejoin="round"/>',
};

/** Line icons for actions on a button, 24 by 24. */
export const LINES = {
  rename: "M4 20h4L19 9l-4-4L4 16zM13 7l4 4",
  move: "M3 18V6a1 1 0 0 1 1-1h5l2 2h8a1 1 0 0 1 1 1v3M3 18a1 1 0 0 0 1 1h6M13 17h8M18 14l3 3-3 3",
  delete: "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v5M14 11v5",
  pair: "M10 14a4 4 0 0 0 5.7 0l3.6-3.6a4 4 0 0 0-5.7-5.7L12 6.3M14 10a4 4 0 0 0-5.7 0l-3.6 3.6a4 4 0 0 0 5.7 5.7l1.6-1.6",
  save: "M5 12l5 5 9-10",
  cancel: "M6 6l12 12M18 6L6 18",
};

export type SolidIcon = keyof typeof SOLID;
export type LineIcon = keyof typeof LINES;
