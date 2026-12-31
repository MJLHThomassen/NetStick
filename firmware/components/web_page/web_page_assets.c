#include "web_page_assets.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include <esp_app_desc.h>

#define TYPE_HTML "text/html; charset=utf-8"
#define TYPE_CSS  "text/css; charset=utf-8"
#define TYPE_JS   "text/javascript; charset=utf-8"
#define TYPE_TEXT "text/plain; charset=utf-8"
#define TYPE_FONT "font/woff2"

#define VERSION_SIZE 17

/**
 * @brief A file of the web page.
 */
typedef struct asset_s
{
    const char* url;
    const char* type;
    bool is_gzip; // the browser has to unpack it
    const char* start;
    const char* end; // just after the last byte
} asset_t;

// The build puts the files in the firmware. This is where they start and end. Files with "gz" are
// compressed with gzip, see make_page.py.
extern const char s_index_html[] asm("_binary_index_html_gz_start");
extern const char s_index_html_end[] asm("_binary_index_html_gz_end");
extern const char s_style_css[] asm("_binary_style_css_gz_start");
extern const char s_style_css_end[] asm("_binary_style_css_gz_end");
extern const char s_app_js[] asm("_binary_app_js_gz_start");
extern const char s_app_js_end[] asm("_binary_app_js_gz_end");
extern const char s_changelog_md[] asm("_binary_changelog_md_gz_start");
extern const char s_changelog_md_end[] asm("_binary_changelog_md_gz_end");
extern const char s_barlow_condensed_bold_woff2[] asm("_binary_barlow_condensed_bold_woff2_start");
extern const char s_barlow_condensed_bold_woff2_end[] asm(
    "_binary_barlow_condensed_bold_woff2_end"
);
extern const char s_barlow_regular_woff2[] asm("_binary_barlow_regular_woff2_start");
extern const char s_barlow_regular_woff2_end[] asm("_binary_barlow_regular_woff2_end");
extern const char s_barlow_semibold_woff2[] asm("_binary_barlow_semibold_woff2_start");
extern const char s_barlow_semibold_woff2_end[] asm("_binary_barlow_semibold_woff2_end");

static const asset_t s_assets[] = {
    {"/", TYPE_HTML, true, s_index_html, s_index_html_end},
    {"/style.css", TYPE_CSS, true, s_style_css, s_style_css_end},
    {"/app.js", TYPE_JS, true, s_app_js, s_app_js_end},
    {"/changelog.md", TYPE_TEXT, true, s_changelog_md, s_changelog_md_end},
    {"/fonts/barlow-condensed-bold.woff2",
     TYPE_FONT,
     false,
     s_barlow_condensed_bold_woff2,
     s_barlow_condensed_bold_woff2_end},
    {"/fonts/barlow-regular.woff2",
     TYPE_FONT,
     false,
     s_barlow_regular_woff2,
     s_barlow_regular_woff2_end},
    {"/fonts/barlow-semibold.woff2",
     TYPE_FONT,
     false,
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
    if (asset->is_gzip)
    {
        httpd_resp_set_hdr(request, "Content-Encoding", "gzip");
    }

    return httpd_resp_send(request, asset->start, asset->end - asset->start);
}
