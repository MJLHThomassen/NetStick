// A block for the machine, the Wi-Fi and the server. Green works. A stick without a server only has
// the first two.
#include "screen_canvas.h"
#include "screen_icon.h"
#include "screen_page_draw.h"
#include "screen_signal.h"

#define MAX_BLOCK_COUNT 3
#define BLOCK_GAP       2
#define WIDE_LENGTH     160 // of all blocks together
#define WIDE_HEIGHT     76
#define UPRIGHT_LENGTH  154
#define UPRIGHT_WIDTH   80
#define ICON_SIZE       42
#define CROSS_X         34 // from the left of the icon
#define ALL_ARCS        3

#define MACHINE_BLOCK 0
#define WIFI_BLOCK    1
#define SERVER_BLOCK  2

/**
 * @brief How a block looks.
 */
typedef struct block_s
{
    screen_color_t color;
    screen_color_t ink; // for the icon and the cross
    bool has_cross;
} block_t;

typedef struct place_s
{
    int x;
    int y;
    int width;
    int height;
} place_t;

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

static int get_block_count(const screen_state_t* state)
{
    return state->sync == SYNC_STATE_ALONE ? 2 : MAX_BLOCK_COUNT;
}

/**
 * @brief Get the place of a block. An upright picture has them below each other.
 */
static place_t get_place(int index, int count)
{
    bool is_upright = screen_canvas_is_upright();
    int length = is_upright ? UPRIGHT_LENGTH : WIDE_LENGTH;
    int size = (length - BLOCK_GAP * (count - 1)) / count;
    int start = index * (size + BLOCK_GAP);

    return is_upright ? (place_t){0, start, UPRIGHT_WIDTH, size}
                      : (place_t){start, 0, size, WIDE_HEIGHT};
}

/**
 * @brief Connect a block to the next one, if both work.
 */
static void draw_link(place_t next)
{
    if (screen_canvas_is_upright())
    {
        screen_canvas_fill(34, next.y - BLOCK_GAP, 12, BLOCK_GAP, SCREEN_COLOR_GREEN);
    }
    else
    {
        screen_canvas_fill(next.x - BLOCK_GAP, 32, BLOCK_GAP, 12, SCREEN_COLOR_GREEN);
    }
}

/**
 * @brief Draw the icon in the middle of a block, and a cross if something is wrong.
 */
static void draw_icon(int index, place_t place, const block_t* block, int signal_dbm)
{
    int x = place.x + (place.width - ICON_SIZE) / 2;
    int y = place.y + (place.height - ICON_SIZE) / 2;

    if (index == WIFI_BLOCK)
    {
        int arcs = block->has_cross ? ALL_ARCS : screen_signal_get_arcs(signal_dbm);
        screen_icon_draw_wifi(x - 1, y - 1, arcs, block->ink, SCREEN_COLOR_DARK_GREEN);
    }
    else
    {
        bool is_machine = index == MACHINE_BLOCK;
        screen_icon_draw(is_machine ? SCREEN_ICON_USB_STICK : SCREEN_ICON_SERVER, x, y, block->ink);
    }

    if (block->has_cross)
    {
        screen_icon_draw_cross(
            x + CROSS_X, y + (screen_canvas_is_upright() ? 31 : 42), block->ink, block->color
        );
    }
}

void screen_page_draw_links(const screen_state_t* state)
{
    const block_t blocks[MAX_BLOCK_COUNT] = {
        [MACHINE_BLOCK] = state->is_machine_connected ? WORKS : NOT_CONNECTED,
        [WIFI_BLOCK] = get_wifi_block(state),
        [SERVER_BLOCK] = get_server_block(state),
    };
    int count = get_block_count(state);

    for (int i = 0; i < count; i++)
    {
        place_t place = get_place(i, count);
        screen_canvas_fill(place.x, place.y, place.width, place.height, blocks[i].color);

        bool is_linked =
            i > 0 && blocks[i - 1].color == WORKS.color && blocks[i].color == WORKS.color;
        if (is_linked)
        {
            draw_link(place);
        }

        draw_icon(i, place, &blocks[i], state->signal_dbm);
    }
}
