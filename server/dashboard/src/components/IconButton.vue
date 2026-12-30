<script setup lang="ts">
const ICONS = {
  rename: "M4 20h4L19 9l-4-4L4 16zM13 7l4 4",
  move: "M3 18V6a1 1 0 0 1 1-1h5l2 2h8a1 1 0 0 1 1 1v3M3 18a1 1 0 0 0 1 1h6M13 17h8M18 14l3 3-3 3",
  delete: "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v5M14 11v5",
  save: "M5 12l5 5 9-10",
  cancel: "M6 6l12 12M18 6L6 18",
};
defineProps<{ icon: keyof typeof ICONS; label: string }>();
</script>

<template>
  <button type="button" class="icon" :class="icon" :title="label" :aria-label="label">
    <svg width="20" height="20" viewBox="0 0 24 24" aria-hidden="true"><path :d="ICONS[icon]" /></svg>
  </button>
</template>

<style>
button.icon { display: inline-grid; place-items: center; flex: none; width: 40px; height: 40px; padding: 0; border: 0; background: none; color: var(--muted); }
button.icon:hover { background: var(--soft); }
button.icon svg { fill: none; stroke: currentColor; stroke-width: 2; stroke-linecap: round; stroke-linejoin: round; }
button.icon.delete { color: var(--bad); }
button.icon.save { color: var(--good); }

@media (max-width: 560px) {
  button.icon { width: 44px; height: 44px; }
}
</style>
