import { nextTick, onBeforeUnmount, shallowRef, type TemplateRef } from "vue";

/**
 * Make a menu that opens under a button. It closes with Escape, or with a click next to it.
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
    area.value!.querySelector<HTMLElement>(".menu button:enabled, .menu a")?.focus();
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
