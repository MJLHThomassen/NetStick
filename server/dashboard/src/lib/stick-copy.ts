// Get a file that is only on a stick. The server asks the stick for it and keeps a temporary copy.
import { computed, onBeforeUnmount, shallowRef } from "vue";
import type { StickCopy } from "../../../src/types.ts";
import { ApiError, api, refresh, showToast } from "../store.ts";
import { messageOf } from "./format.ts";
import type { Source } from "./previews.ts";

export type OwnFileCopy = ReturnType<typeof useStickCopy>;

/** The copy is deleted when the component is gone. */
export function useStickCopy(stickId: number, path: string) {
  const name = path.slice(path.lastIndexOf("/") + 1);
  const copy = shallowRef<StickCopy | null>(null);
  const problem = shallowRef("");
  /** True while the file is on its way to the library. */
  const saving = shallowRef(false);
  /** True if the file is in the library. It stays in the list until the next sync. */
  const saved = shallowRef(false);
  /** Is a message if the library already has another file with this name. */
  const conflict = shallowRef("");
  let loading: Promise<boolean> | null = null;
  let isGone = false;

  const source = computed<Source | null>(() => copy.value?.ready
    ? { name, size: copy.value.size, key: copy.value.id, url: `/api/copies/${copy.value.id}/content` }
    : null);

  function close() {
    if (copy.value) void api("DELETE", `/api/copies/${copy.value.id}`).catch(() => {});
    copy.value = null;
  }
  onBeforeUnmount(() => {
    isGone = true;
    close();
  });

  async function fetchCopy(): Promise<boolean> {
    problem.value = "";
    try {
      copy.value = await api<StickCopy>("POST", `/api/sticks/${stickId}/copies`, { path });
      while (!copy.value.ready) {
        if (copy.value.error) throw new Error(copy.value.error);
        await new Promise((done) => setTimeout(done, 400));
        if (isGone) return false;
        copy.value = await api<StickCopy>("GET", `/api/copies/${copy.value.id}`);
      }
      return true;
    } catch (error) {
      problem.value = messageOf(error);
      close();
      return false;
    } finally {
      if (isGone) close();
    }
  }

  /**
   * Get the file from the stick, unless we already have it.
   * @returns True if it worked
   */
  function load(): Promise<boolean> {
    if (source.value) return Promise.resolve(true);
    return (loading ??= fetchCopy().finally(() => (loading = null)));
  }

  /**
   * Put the file in the library.
   * @returns True if it worked
   */
  async function save(replace = false): Promise<boolean> {
    if (saving.value) return false;
    saving.value = true;
    conflict.value = "";
    try {
      if (!(await load())) return false;
      await api("POST", `/api/copies/${copy.value!.id}/library`, { replace });
      saved.value = true;
      await refresh();
      showToast(`${name} is on the server now`);
      return true;
    } catch (error) {
      if (error instanceof ApiError && error.canReplace) conflict.value = error.message;
      else problem.value = messageOf(error);
      return false;
    } finally {
      saving.value = false;
    }
  }

  return { name, path, copy, source, problem, saving, saved, conflict, load, save };
}
