#include "web_page_assets.h"

#include <stddef.h>
#include <string.h>

#include <esp_app_desc.h>

#define TYPE_HTML "text/html; charset=utf-8"
#define TYPE_CSS  "text/css; charset=utf-8"
#define TYPE_JS   "text/javascript; charset=utf-8"
#define TYPE_FONT "font/woff2"

#define VERSION_SIZE 17

/**
 * @brief A file of the web page.
 */
typedef struct asset_s
{
    const char* url;
    const char* type;
    const char* start;
    const char* end; // just after the last byte
} asset_t;

// The build puts the files in the firmware. This is where they start and end.
extern const char s_index_html[] asm("_binary_index_html_start");
extern const char s_index_html_end[] asm("_binary_index_html_end");
extern const char s_style_css[] asm("_binary_style_css_start");
extern const char s_style_css_end[] asm("_binary_style_css_end");
extern const char s_api_js[] asm("_binary_api_js_start");
extern const char s_api_js_end[] asm("_binary_api_js_end");
extern const char s_app_js[] asm("_binary_app_js_start");
extern const char s_app_js_end[] asm("_binary_app_js_end");
extern const char s_cards_js[] asm("_binary_cards_js_start");
extern const char s_cards_js_end[] asm("_binary_cards_js_end");
extern const char s_changes_js[] asm("_binary_changes_js_start");
extern const char s_changes_js_end[] asm("_binary_changes_js_end");
extern const char s_designs_js[] asm("_binary_designs_js_start");
extern const char s_designs_js_end[] asm("_binary_designs_js_end");
extern const char s_dom_js[] asm("_binary_dom_js_start");
extern const char s_dom_js_end[] asm("_binary_dom_js_end");
extern const char s_files_js[] asm("_binary_files_js_start");
extern const char s_files_js_end[] asm("_binary_files_js_end");
extern const char s_icons_js[] asm("_binary_icons_js_start");
extern const char s_icons_js_end[] asm("_binary_icons_js_end");
extern const char s_preview_js[] asm("_binary_preview_js_start");
extern const char s_preview_js_end[] asm("_binary_preview_js_end");
extern const char s_restart_js[] asm("_binary_restart_js_start");
extern const char s_restart_js_end[] asm("_binary_restart_js_end");
extern const char s_screen_preview_js[] asm("_binary_screen_preview_js_start");
extern const char s_screen_preview_js_end[] asm("_binary_screen_preview_js_end");
extern const char s_screen_js[] asm("_binary_screen_js_start");
extern const char s_screen_js_end[] asm("_binary_screen_js_end");
extern const char s_settings_js[] asm("_binary_settings_js_start");
extern const char s_settings_js_end[] asm("_binary_settings_js_end");
extern const char s_setup_js[] asm("_binary_setup_js_start");
extern const char s_setup_js_end[] asm("_binary_setup_js_end");
extern const char s_tree_js[] asm("_binary_tree_js_start");
extern const char s_tree_js_end[] asm("_binary_tree_js_end");
extern const char s_barlow_condensed_bold_woff2[] asm("_binary_barlow_condensed_bold_woff2_start");
extern const char s_barlow_condensed_bold_woff2_end[] asm(
    "_binary_barlow_condensed_bold_woff2_end"
);
extern const char s_barlow_regular_woff2[] asm("_binary_barlow_regular_woff2_start");
extern const char s_barlow_regular_woff2_end[] asm("_binary_barlow_regular_woff2_end");
extern const char s_barlow_semibold_woff2[] asm("_binary_barlow_semibold_woff2_start");
extern const char s_barlow_semibold_woff2_end[] asm("_binary_barlow_semibold_woff2_end");

static const asset_t s_assets[] = {
    {"/", TYPE_HTML, s_index_html, s_index_html_end},
    {"/style.css", TYPE_CSS, s_style_css, s_style_css_end},
    {"/api.js", TYPE_JS, s_api_js, s_api_js_end},
    {"/app.js", TYPE_JS, s_app_js, s_app_js_end},
    {"/cards.js", TYPE_JS, s_cards_js, s_cards_js_end},
    {"/changes.js", TYPE_JS, s_changes_js, s_changes_js_end},
    {"/designs.js", TYPE_JS, s_designs_js, s_designs_js_end},
    {"/dom.js", TYPE_JS, s_dom_js, s_dom_js_end},
    {"/files.js", TYPE_JS, s_files_js, s_files_js_end},
    {"/icons.js", TYPE_JS, s_icons_js, s_icons_js_end},
    {"/preview.js", TYPE_JS, s_preview_js, s_preview_js_end},
    {"/restart.js", TYPE_JS, s_restart_js, s_restart_js_end},
    {"/screen-preview.js", TYPE_JS, s_screen_preview_js, s_screen_preview_js_end},
    {"/screen.js", TYPE_JS, s_screen_js, s_screen_js_end},
    {"/settings.js", TYPE_JS, s_settings_js, s_settings_js_end},
    {"/setup.js", TYPE_JS, s_setup_js, s_setup_js_end},
    {"/tree.js", TYPE_JS, s_tree_js, s_tree_js_end},
    {"/fonts/barlow-condensed-bold.woff2",
     TYPE_FONT,
     s_barlow_condensed_bold_woff2,
     s_barlow_condensed_bold_woff2_end},
    {"/fonts/barlow-regular.woff2", TYPE_FONT, s_barlow_regular_woff2, s_barlow_regular_woff2_end},
    {"/fonts/barlow-semibold.woff2",
     TYPE_FONT,
     s_barlow_semibold_woff2,
     s_barlow_semibold_woff2_end},
};

static const asset_t* find_asset(const char* url)
{
    size_t length = strcspn(url, "?"); // ignore what comes after a question mark

    for (size_t i = 0; i < sizeof(s_assets) / sizeof(s_assets[0]); i++)
    {
        const asset_t* asset = &s_assets[i];
        if (strlen(asset->url) == length && strncmp(asset->url, url, length) == 0)
        {
            return asset;
        }
    }

    return NULL;
}

/**
 * @brief Check if the browser already has the files of this firmware.
 */
static bool has_browser_version(httpd_req_t* request, const char* version)
{
    char browser_version[VERSION_SIZE] = "";
    httpd_req_get_hdr_value_str(request, "If-None-Match", browser_version, sizeof(browser_version));
    return strcmp(browser_version, version) == 0;
}

esp_err_t web_page_assets_handle_get(httpd_req_t* request)
{
    const asset_t* asset = find_asset(request->uri);
    if (asset == NULL)
    {
        return ESP_ERR_NOT_FOUND;
    }

    // Every build has another checksum. The first letters are enough. The quotes belong to it.
    char version[VERSION_SIZE] = "\"";
    esp_app_get_elf_sha256(&version[1], VERSION_SIZE - 2);
    strlcat(version, "\"", sizeof(version));

    httpd_resp_set_hdr(request, "ETag", version);
    httpd_resp_set_hdr(request, "Cache-Control", "no-cache"); // always ask if there is a new one
    httpd_resp_set_hdr(request, "X-Frame-Options", "DENY");   // don't show this in another website

    if (has_browser_version(request, version))
    {
        httpd_resp_set_status(request, "304 Not Modified");
        return httpd_resp_send(request, NULL, 0);
    }

    httpd_resp_set_type(request, asset->type);
    return httpd_resp_send(request, asset->start, asset->end - asset->start);
}
