// A block for the machine, the Wi-Fi and the server. Green works.
#include "screen_canvas.h"
#include "screen_icon.h"
#include "screen_page_draw.h"
#include "screen_signal.h"

#define BLOCK_COUNT 3
#define ALL_ARCS    3

/**
 * @brief How a block looks.
 */
typedef struct block_s
{
    screen_color_t color;
    screen_color_t ink; // for the icon
    bool has_cross;
} block_t;

typedef struct position_s
{
    int x;
    int y;
} position_t;

static const block_t WORKS = {SCREEN_COLOR_GREEN, SCREEN_COLOR_INK, false};
static const block_t KEEPS_TRYING = {SCREEN_COLOR_ORANGE, SCREEN_COLOR_INK, true};
static const block_t NEEDS_USER = {SCREEN_COLOR_RED, SCREEN_COLOR_INK, true};
static const block_t NOT_SET_UP = {SCREEN_COLOR_PURPLE, SCREEN_COLOR_INK, true};
static const block_t NOT_CONNECTED = {SCREEN_COLOR_OFF, SCREEN_COLOR_GREY, true};
static const block_t NOT_KNOWN = {SCREEN_COLOR_OFF, SCREEN_COLOR_GREY, false};

static block_t get_wifi_block(const screen_state_t* state)
{
    switch (state->network)
    {
        case NETWORK_STATE_ONLINE:
            return WORKS;
        case NETWORK_STATE_CONNECTING:
            return KEEPS_TRYING;
        default:
            return NEEDS_USER;
    }
}

static block_t get_server_block(const screen_state_t* state)
{
    if (state->network != NETWORK_STATE_ONLINE)
    {
        return NOT_KNOWN; // the stick can't check the server without Wi-Fi
    }

    switch (state->sync)
    {
        case SYNC_STATE_NOT_PAIRED:
        case SYNC_STATE_PAIRING:
        case SYNC_STATE_REMOVED:
            return NOT_SET_UP;
        case SYNC_STATE_NO_ANSWER:
            return NEEDS_USER;
        case SYNC_STATE_CONNECTING:
            return NOT_KNOWN;
        case SYNC_STATE_OFFLINE:
            return KEEPS_TRYING;
        default:
            return WORKS;
    }
}

/**
 * @brief Get the place of a block. An upright picture has them below each other.
 */
static position_t get_position(int index)
{
    if (screen_canvas_is_upright())
    {
        return (position_t){.x = 0, .y = index * 52};
    }

    return (position_t){.x = index * 54, .y = 0};
}

static void draw_block(int index, const block_t* block)
{
    position_t position = get_position(index);
    bool is_upright = screen_canvas_is_upright();
    screen_canvas_fill(
        position.x, position.y, is_upright ? 80 : 52, is_upright ? 50 : 76, block->color
    );
}

/**
 * @brief Connect a block to the next one, if both work.
 */
static void draw_link(int index)
{
    position_t next = get_position(index + 1);

    if (screen_canvas_is_upright())
    {
        screen_canvas_fill(34, next.y - 2, 12, 2, SCREEN_COLOR_GREEN);
    }
    else
    {
        screen_canvas_fill(next.x - 2, 32, 2, 12, SCREEN_COLOR_GREEN);
    }
}

static void draw_icons(const screen_state_t* state, const block_t* blocks)
{
    // Where the icon and the cross are in a block.
    bool is_upright = screen_canvas_is_upright();
    int x = is_upright ? 19 : 5;
    int y = is_upright ? 5 : 16;
    int cross_x = is_upright ? 56 : 39;
    int cross_y = is_upright ? 36 : 58;

    position_t machine = get_position(0);
    screen_icon_draw(SCREEN_ICON_USB_PLUG, machine.x + x, machine.y + y, blocks[0].ink);

    position_t wifi = get_position(1);
    int arcs = blocks[1].has_cross ? ALL_ARCS : screen_signal_get_arcs(state->signal_dbm);
    screen_icon_draw_wifi(
        wifi.x + x - 1, wifi.y + y - 3, arcs, blocks[1].ink, SCREEN_COLOR_DARK_GREEN
    );

    position_t server = get_position(2);
    screen_icon_draw(SCREEN_ICON_SERVER, server.x + x, server.y + y, blocks[2].ink);

    for (int i = 0; i < BLOCK_COUNT; i++)
    {
        if (blocks[i].has_cross)
        {
            position_t position = get_position(i);
            screen_icon_draw_cross(
                position.x + cross_x, position.y + cross_y, blocks[i].ink, blocks[i].color
            );
        }
    }
}

void screen_page_draw_links(const screen_state_t* state)
{
    const block_t blocks[BLOCK_COUNT] = {
        state->is_machine_connected ? WORKS : NOT_CONNECTED,
        get_wifi_block(state),
        get_server_block(state),
    };

    for (int i = 0; i < BLOCK_COUNT; i++)
    {
        draw_block(i, &blocks[i]);
    }

    for (int i = 0; i < BLOCK_COUNT - 1; i++)
    {
        if (blocks[i].color == WORKS.color && blocks[i + 1].color == WORKS.color)
        {
            draw_link(i);
        }
    }

    draw_icons(state, blocks);
}
