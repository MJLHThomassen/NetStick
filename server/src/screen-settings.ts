// The choices for the small screen on a stick. The firmware uses the same names, see web_page_screen.c.

/** Degrees, the name, and the side where the USB plug is then. */
export const SCREEN_TURNS = [
  { turn: 0, name: "Wide", plug: "right" },
  { turn: 180, name: "Wide", plug: "left" },
  { turn: 90, name: "Upright", plug: "top" },
  { turn: 270, name: "Upright", plug: "bottom" },
];
export const SCREEN_SECONDS = [3, 5, 10, 20, 30];
export const SCREEN_PAGES = {
  links: "Connections",
  wifi: "Wi-Fi",
  server: "Server",
  space: "Free space",
  file: "Newest file",
  open: "QR code for its page",
  name: "Name of the stick",
};
