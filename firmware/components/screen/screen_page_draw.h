#ifndef SCREEN_PAGE_DRAW_H
#define SCREEN_PAGE_DRAW_H

#include "screen_state.h"

// The functions that draw the pages, for screen_page.c. The picture is already empty.

void screen_page_draw_problem(const screen_state_t* state);
void screen_page_draw_links(const screen_state_t* state);
void screen_page_draw_wifi(const screen_state_t* state);
void screen_page_draw_setup(const screen_state_t* state);
void screen_page_draw_server(const screen_state_t* state);
void screen_page_draw_space(const screen_state_t* state);
void screen_page_draw_file(const screen_state_t* state);
void screen_page_draw_open(const screen_state_t* state);
void screen_page_draw_name(const screen_state_t* state);
void screen_page_draw_firmware(const screen_state_t* state);

#endif // SCREEN_PAGE_DRAW_H
