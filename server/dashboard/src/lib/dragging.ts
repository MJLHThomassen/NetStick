import { shallowRef } from "vue";
import { dragged, move, tree } from "../store.ts";
import type { Item, Kind } from "../../../src/tree.ts";

/** Make an element draggable. Put `events` on the element with v-on. */
export function useDraggable(get: () => { kind: Kind; item: Item }) {
  const isDragged = shallowRef(false);
  const events = {
    dragstart(event: DragEvent) {
      dragged.value = get();
      event.dataTransfer!.effectAllowed = "move";
      event.dataTransfer!.setData("text/plain", get().item.name);
      // Wait, so the picture under the mouse is not faded too.
      setTimeout(() => (isDragged.value = dragged.value !== null));
    },
    dragend() {
      dragged.value = null;
      isDragged.value = false;
    },
  };
  return { isDragged, events };
}

/** Let the user drop files and folders on an element to move them. Put `events` on the element with v-on. */
export function useDropTarget(folderId: () => number | null) {
  const isTarget = shallowRef(false);
  const fits = () => dragged.value !== null && tree.value.canMoveTo(dragged.value.kind, dragged.value.item.id, folderId());
  const events = {
    dragover(event: DragEvent) {
      if (!fits()) return;
      event.preventDefault();
      isTarget.value = true;
    },
    dragleave(event: DragEvent) {
      if (!(event.currentTarget as Node).contains(event.relatedTarget as Node | null)) isTarget.value = false;
    },
    drop(event: DragEvent) {
      if (!fits()) return;
      event.preventDefault();
      isTarget.value = false;
      void move(dragged.value!.kind, dragged.value!.item, folderId());
    },
  };
  return { isTarget, events };
}
