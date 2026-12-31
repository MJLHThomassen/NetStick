<script setup lang="ts">
import { onMounted, shallowRef } from "vue";
import AccountMenu from "./components/AccountMenu.vue";
import ToastMessage from "./components/ToastMessage.vue";
import { messageOf } from "./lib/format.ts";
import LibraryPage from "./pages/LibraryPage.vue";
import SignIn from "./pages/SignIn.vue";
import StickFilesPage from "./pages/StickFilesPage.vue";
import SticksPage from "./pages/SticksPage.vue";
import { page, session, start } from "./store.ts";

const problem = shallowRef("");
onMounted(() => start().catch((error) => (problem.value = messageOf(error))));
</script>

<template>
  <header>
    <img src="/icon.svg" alt="" width="28" height="28">
    <h1>NetStick</h1>
    <template v-if="session.signedIn">
      <nav>
        <a href="#library" :aria-current="page.name === 'library' ? 'page' : undefined">Library</a>
        <a href="#sticks" :aria-current="page.name === 'sticks' ? 'page' : undefined">Sticks</a>
      </nav>
      <span class="spacer"></span>
      <AccountMenu />
    </template>
  </header>
  <main>
    <template v-if="session.signedIn">
      <StickFilesPage v-if="page.stick" :key="page.stick.id" :stick="page.stick" />
      <SticksPage v-else-if="page.name === 'sticks'" />
      <LibraryPage v-else :folder="page.folder" />
    </template>
    <SignIn v-else-if="session.signedIn === false" />
    <p v-else class="error">{{ problem }}</p>
  </main>
  <footer v-if="session.signedIn" id="version" class="small muted">NetStick {{ session.version }}</footer>
  <ToastMessage />
</template>

<style>
header { display: flex; align-items: center; gap: var(--space-3); min-height: 58px; padding: 0 20px; border-bottom: 1px solid var(--border); background: var(--surface); }
nav { display: flex; align-self: stretch; margin-left: var(--space-3); }
nav a { display: flex; align-items: center; padding: 3px 12px 0; border-bottom: 3px solid transparent; color: var(--muted); text-decoration: none; }
nav a:hover { color: var(--text); }
nav a[aria-current] { border-color: var(--accent); color: var(--text); font-weight: 600; }
main { max-width: 1200px; margin: 0 auto; padding: var(--space-5) 20px 60px; }
footer { padding: 0 20px 24px; text-align: center; }

@media (max-width: 560px) {
  header { gap: 6px; padding: 0 12px; }
  header h1 { display: none; }
  nav { margin-left: 4px; }
  main { padding: var(--space-4) 12px 60px; }
}
</style>
