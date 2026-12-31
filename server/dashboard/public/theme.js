// Use the saved light or dark mode before the page is drawn, so it doesn't flash.
const savedTheme = localStorage.getItem("netstick-theme");
if (savedTheme === "light" || savedTheme === "dark") document.documentElement.dataset.theme = savedTheme;
