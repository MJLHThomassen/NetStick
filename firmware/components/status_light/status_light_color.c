#include "status_light_color.h"

#include "firmware_update.h"
#include "network.h"
#include "storage.h"
#include "sync.h"

#define SLOW_BLINK_MS 1000
#define FAST_BLINK_MS 200

static const status_light_color_t OFF = {0, 0, 0};
static const status_light_color_t WHITE = {20, 20, 20};
static const status_light_color_t RED = {40, 0, 0};
static const status_light_color_t ORANGE = {40, 12, 0};
static const status_light_color_t GREEN = {0, 10, 0};
static const status_light_color_t BLUE = {0, 0, 40};
static const status_light_color_t PURPLE = {30, 0, 30};

/**
 * @brief Make a color blink.
 *
 * @param[in] color The color
 * @param[in] time_ms The time now
 * @param[in] blink_ms How long the light is on, and then how long it is off
 *
 * @return The color, or OFF
 */
static status_light_color_t blink(status_light_color_t color, uint32_t time_ms, uint32_t blink_ms)
{
    bool is_on = (time_ms / blink_ms) % 2 == 0;
    return is_on ? color : OFF;
}

static status_light_color_t get_sync_color(uint32_t time_ms)
{
    switch (sync_get_state())
    {
        case SYNC_STATE_NOT_PAIRED:
        case SYNC_STATE_PAIRING:
        case SYNC_STATE_REMOVED:
            return blink(PURPLE, time_ms, SLOW_BLINK_MS);

        case SYNC_STATE_NO_ANSWER:
            return blink(RED, time_ms, SLOW_BLINK_MS);

        case SYNC_STATE_OFFLINE:
        case SYNC_STATE_FAILED:
            return blink(ORANGE, time_ms, SLOW_BLINK_MS);

        case SYNC_STATE_WAITING:
            return blink(GREEN, time_ms, SLOW_BLINK_MS);

        default:
            return GREEN;
    }
}

status_light_color_t status_light_color_get(uint32_t time_ms, bool is_button_held)
{
    if (is_button_held)
    {
        return blink(WHITE, time_ms, FAST_BLINK_MS);
    }

    if (!storage_is_ok())
    {
        return RED;
    }

    char version[SETTINGS_FIRMWARE_VERSION_SIZE];
    if (storage_is_taken() || firmware_update_is_busy(version))
    {
        return ORANGE;
    }

    switch (network_get_state())
    {
        case NETWORK_STATE_SETUP:
        {
            bool has_error = network_get_error() != NULL;
            return blink(has_error ? RED : BLUE, time_ms, SLOW_BLINK_MS);
        }

        case NETWORK_STATE_CONNECTING:
            return blink(BLUE, time_ms, FAST_BLINK_MS);

        default:
            return get_sync_color(time_ms);
    }
}

bool status_light_color_equals(status_light_color_t a, status_light_color_t b)
{
    return a.red == b.red && a.green == b.green && a.blue == b.blue;
}
