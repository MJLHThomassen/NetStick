#include "screen_setup.h"

#include <stdio.h>

#include "screen_qr.h"

#define PAGE_ADDRESS "192.168.4.1"
#define QR_TEXT_SIZE 64

void screen_setup_draw_qr(const screen_state_t* state, int size)
{
    char text[QR_TEXT_SIZE] = "HTTP://" PAGE_ADDRESS;

    if (!state->has_phone)
    {
        snprintf(text, sizeof(text), "WIFI:T:nopass;S:%s;;", state->setup_name);
    }

    screen_qr_draw(text, size);
}

const char* screen_setup_get_text(const screen_state_t* state)
{
    return state->has_phone ? PAGE_ADDRESS : state->setup_name;
}
