import { nextTick, onBeforeUnmount, shallowRef, type TemplateRef } from "vue";

const MARGIN = 8;

/**
 * Make a menu that opens under a button. It stays inside the page. It closes with Escape, or with a click next to it.
 * @param area The element with the button and the menu
 */
export function useMenu(area: TemplateRef<HTMLElement>) {
  const isOpen = shallowRef(false);

  const hideOutside = (event: MouseEvent) => {
    if (!area.value!.contains(event.target as Node)) hide();
  };

  async function toggle() {
    if (isOpen.value) return hide();
    isOpen.value = true;
    document.addEventListener("mousedown", hideOutside);
    await nextTick();
    const menu = area.value!.querySelector<HTMLElement>(".menu")!;
    const outside = MARGIN - menu.getBoundingClientRect().left;
    if (outside > 0) menu.style.right = `${parseFloat(getComputedStyle(menu).right) - outside}px`;
    area.value!.querySelector<HTMLElement>(".menu button:enabled, .menu input:enabled, .menu a")?.focus();
  }

  function hide() {
    isOpen.value = false;
    document.removeEventListener("mousedown", hideOutside);
  }
  onBeforeUnmount(hide);

  /** Close the menu and go back to the button. */
  function escape() {
    hide();
    area.value!.querySelector("button")!.focus();
  }

  return { isOpen, toggle, hide, escape };
}
