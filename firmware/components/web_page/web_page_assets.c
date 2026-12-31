#include "web_page_assets.h"

#include <stddef.h>
#include <string.h>

#include <esp_app_desc.h>

#define TYPE_HTML "text/html; charset=utf-8"
#define TYPE_CSS  "text/css; charset=utf-8"
#define TYPE_JS   "text/javascript; charset=utf-8"

#define VERSION_SIZE 17

/**
 * @brief A file of the web page.
 */
typedef struct asset_s
{
    const char* url;
    const char* type;
    const char* text;
} asset_t;

// The build puts the files in the firmware. This is where they start.
extern const char s_index_html[] asm("_binary_index_html_start");
extern const char s_style_css[] asm("_binary_style_css_start");
extern const char s_api_js[] asm("_binary_api_js_start");
extern const char s_app_js[] asm("_binary_app_js_start");
extern const char s_cards_js[] asm("_binary_cards_js_start");
extern const char s_changes_js[] asm("_binary_changes_js_start");
extern const char s_designs_js[] asm("_binary_designs_js_start");
extern const char s_dom_js[] asm("_binary_dom_js_start");
extern const char s_files_js[] asm("_binary_files_js_start");
extern const char s_preview_js[] asm("_binary_preview_js_start");
extern const char s_restart_js[] asm("_binary_restart_js_start");
extern const char s_screen_js[] asm("_binary_screen_js_start");
extern const char s_settings_js[] asm("_binary_settings_js_start");
extern const char s_setup_js[] asm("_binary_setup_js_start");
extern const char s_tree_js[] asm("_binary_tree_js_start");

static const asset_t s_assets[] = {
    {"/", TYPE_HTML, s_index_html},
    {"/style.css", TYPE_CSS, s_style_css},
    {"/api.js", TYPE_JS, s_api_js},
    {"/app.js", TYPE_JS, s_app_js},
    {"/cards.js", TYPE_JS, s_cards_js},
    {"/changes.js", TYPE_JS, s_changes_js},
    {"/designs.js", TYPE_JS, s_designs_js},
    {"/dom.js", TYPE_JS, s_dom_js},
    {"/files.js", TYPE_JS, s_files_js},
    {"/preview.js", TYPE_JS, s_preview_js},
    {"/restart.js", TYPE_JS, s_restart_js},
    {"/screen.js", TYPE_JS, s_screen_js},
    {"/settings.js", TYPE_JS, s_settings_js},
    {"/setup.js", TYPE_JS, s_setup_js},
    {"/tree.js", TYPE_JS, s_tree_js},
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
    return httpd_resp_sendstr(request, asset->text);
}
