<script setup lang="ts">
import { onMounted, shallowRef } from "vue";
import AccountMenu from "./components/AccountMenu.vue";
import GitHubIcon from "./components/GitHubIcon.vue";
import SiteNav from "./components/SiteNav.vue";
import ThemeButton from "./components/ThemeButton.vue";
import ToastMessage from "./components/ToastMessage.vue";
import SettingsDialog from "./components/SettingsDialog.vue";
import { messageOf } from "./lib/format.ts";
import ChangelogPage from "./pages/ChangelogPage.vue";
import LogsPage from "./pages/LogsPage.vue";
import TrashPage from "./pages/TrashPage.vue";
import LibraryPage from "./pages/LibraryPage.vue";
import SignIn from "./pages/SignIn.vue";
import StickFilesPage from "./pages/StickFilesPage.vue";
import SticksPage from "./pages/SticksPage.vue";
import { isNarrow } from "./lib/narrow.ts";
import { GITHUB, page, session, showsFilePage, showsSettings, start } from "./store.ts";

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
    <a v-if="session.signedIn" href="#changelog" class="version small" :aria-current="page.name === 'changelog' ? 'page' : undefined" :title="`Version ${session.version}, see what's new`" :aria-label="`Version ${session.version}, see what's new`">{{ session.version }}</a>
    <a v-if="!isNarrow" :href="GITHUB" target="_blank" rel="noopener" class="github" title="NetStick on GitHub" aria-label="NetStick on GitHub"><GitHubIcon /></a>
    <ThemeButton />
    <AccountMenu v-if="session.signedIn" />
  </header>
  <main v-show="!showsFilePage">
    <template v-if="session.signedIn">
      <StickFilesPage v-if="page.stick" :key="page.stick.id" :stick="page.stick" />
      <SticksPage v-else-if="page.name === 'sticks'" />
      <LogsPage v-else-if="page.name === 'logs'" />
      <TrashPage v-else-if="page.name === 'trash'" />
      <ChangelogPage v-else-if="page.name === 'changelog'" />
      <LibraryPage v-else :folder="page.folder" />
    </template>
    <SignIn v-else-if="session.signedIn === false" />
    <p v-else class="error">{{ problem }}</p>
  </main>
  <div id="file-page"></div>
  <SettingsDialog v-if="session.signedIn && showsSettings" />
  <ToastMessage />
</template>

<style>
header { display: flex; align-items: center; gap: var(--space-3); min-height: 58px; padding: 0 20px; border-bottom: 1px solid var(--border); background: var(--surface); }
.logo { display: flex; align-items: center; gap: var(--space-3); min-height: var(--control-size); color: inherit; text-decoration: none; }
.logo:hover { color: var(--accent); }
.github { display: grid; place-content: center; width: var(--control-size); height: var(--control-size); color: var(--muted); }
.github:hover { background: var(--soft); color: var(--text); }
.version { display: flex; flex: none; align-items: center; min-height: var(--control-size); padding: 0 var(--space-2); color: var(--muted); text-decoration: none; }
.version:hover, .version[aria-current] { background: var(--soft); color: var(--text); }
main { max-width: 1200px; margin: 0 auto; padding: var(--space-5) 20px 60px; }
#file-page:not(:empty) { padding: var(--space-3) 16px 40px; }

@media (max-width: 700px) {
  .logo span { display: none; }
}
@media (max-width: 560px) {
  header { gap: 6px; padding: 0 12px; }
  main { padding: var(--space-4) 12px 60px; }
}
@media (max-width: 360px) {
  header { gap: 0; padding: 0 4px; }
  nav a { padding: 3px 5px 0; }
  /* The version gives way if a stick has a problem and the tab gets wider. */
  .version { flex: 0 1 auto; min-width: 0; padding: 0 2px; overflow: hidden; }
}
</style>
