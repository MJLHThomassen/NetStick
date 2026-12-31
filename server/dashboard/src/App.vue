<script setup lang="ts">
import { onMounted, shallowRef } from "vue";
import AccountMenu from "./components/AccountMenu.vue";
import SiteNav from "./components/SiteNav.vue";
import ThemeButton from "./components/ThemeButton.vue";
import ToastMessage from "./components/ToastMessage.vue";
import { messageOf } from "./lib/format.ts";
import DeletedPage from "./pages/DeletedPage.vue";
import LibraryPage from "./pages/LibraryPage.vue";
import SignIn from "./pages/SignIn.vue";
import StickFilesPage from "./pages/StickFilesPage.vue";
import SticksPage from "./pages/SticksPage.vue";
import { page, session, showsFilePage, start } from "./store.ts";

const problem = shallowRef("");
onMounted(() => start().catch((error) => (problem.value = messageOf(error))));
</script>

<template>
  <header>
    <h1><a href="#library" class="logo" title="Go to the library" aria-label="NetStick, go to the library">
      <img src="/icon.svg" alt="" width="28" height="28"><span>NetStick</span>
    </a></h1>
    <SiteNav v-if="session.signedIn" />
    <span class="spacer"></span>
    <ThemeButton />
    <AccountMenu v-if="session.signedIn" />
  </header>
  <main v-show="!showsFilePage">
    <template v-if="session.signedIn">
      <StickFilesPage v-if="page.stick" :key="page.stick.id" :stick="page.stick" />
      <SticksPage v-else-if="page.name === 'sticks'" />
      <DeletedPage v-else-if="page.name === 'deleted'" />
      <LibraryPage v-else :folder="page.folder" />
    </template>
    <SignIn v-else-if="session.signedIn === false" />
    <p v-else class="error">{{ problem }}</p>
  </main>
  <div id="file-page"></div>
  <footer v-if="session.signedIn" v-show="!showsFilePage" id="version" class="small muted">NetStick {{ session.version }}</footer>
  <ToastMessage />
</template>

<style>
header { display: flex; align-items: center; gap: var(--space-3); min-height: 58px; padding: 0 20px; border-bottom: 1px solid var(--border); background: var(--surface); }
.logo { display: flex; align-items: center; gap: var(--space-3); min-height: var(--control-size); color: inherit; text-decoration: none; }
.logo:hover { color: var(--accent); }
main { max-width: 1200px; margin: 0 auto; padding: var(--space-5) 20px 60px; }
#file-page:not(:empty) { padding: var(--space-3) 16px 40px; }
footer { padding: 0 20px 24px; text-align: center; }

@media (max-width: 560px) {
  header { gap: 6px; padding: 0 12px; }
  .logo span { display: none; }
  main { padding: var(--space-4) 12px 60px; }
}
</style>
