#ifndef SCREEN_COLOR_H
#define SCREEN_COLOR_H

#include <stdint.h>

/**
 * @brief A color as 0xRRGGBB: red, green and blue, from 00 to FF.
 */
typedef uint32_t screen_color_t;

// What the colors mean is in the NetStick design system.
#define SCREEN_COLOR_BACKGROUND 0x0C0E12
#define SCREEN_COLOR_TEXT       0xF4F6FA
#define SCREEN_COLOR_GREY       0xBEC6D2 // less important text
#define SCREEN_COLOR_OFF        0x3A404C // not connected, or the empty part of a bar
#define SCREEN_COLOR_WHITE      0xFFFFFF
#define SCREEN_COLOR_INK        0x0A0C10 // text and icons on a bright color

#define SCREEN_COLOR_GREEN  0x46D38C // works
#define SCREEN_COLOR_ORANGE 0xFF9F1C // the stick is busy, or keeps trying
#define SCREEN_COLOR_RED    0xFF6258 // the user may have to do something
#define SCREEN_COLOR_PURPLE 0xC88CFF // no server yet, or new firmware

#define SCREEN_COLOR_BLUE   0x5C96FF // Wi-Fi
#define SCREEN_COLOR_TEAL   0x38CDC8 // the server
#define SCREEN_COLOR_YELLOW 0xFFD040 // storage
#define SCREEN_COLOR_LIME   0xB2DE52
#define SCREEN_COLOR_PINK   0xFF82B0
#define SCREEN_COLOR_SAND   0xECC898
#define SCREEN_COLOR_CLOTH  0xF7F4EE

// Darker parts on a bright color.
#define SCREEN_COLOR_DARK_GREEN  0x268C5C
#define SCREEN_COLOR_DARK_ORANGE 0xA66208
#define SCREEN_COLOR_DARK_BLUE   0x3460BE
#define SCREEN_COLOR_DARK_YELLOW 0xD68400
#define SCREEN_COLOR_DARK_WHITE  0xC4CAD4

#endif // SCREEN_COLOR_H
