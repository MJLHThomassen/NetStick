/**
 * Copy a text with a hidden field, like with Ctrl+C. This works on every page.
 * @returns False if the browser doesn't allow it
 */
function copyFromField(text: string): boolean {
  const field = document.createElement("textarea");
  const focused = document.activeElement;
  field.value = text;
  field.readOnly = true;
  field.style.cssText = "position: fixed; top: 0; opacity: 0";
  document.body.append(field);
  field.select();
  const isCopied = document.execCommand("copy");
  field.remove();
  if (focused instanceof HTMLElement) focused.focus();
  return isCopied;
}

/**
 * Copy a text to the clipboard.
 * @returns False if the browser doesn't allow it
 */
export async function copyText(text: string): Promise<boolean> {
  try {
    await navigator.clipboard.writeText(text); // only works on an https page and on localhost
    return true;
  } catch {
    return copyFromField(text);
  }
}
