#ifndef SCREEN_FILE_TYPE_H
#define SCREEN_FILE_TYPE_H

#include "assets/screen_assets.h"
#include "screen_color.h"

/**
 * @brief How the screen shows a kind of file.
 */
typedef struct screen_file_type_s
{
    screen_icon_t icon;
    screen_color_t color; // behind the icon
} screen_file_type_t;

/**
 * @brief Find the kind of a file.
 *
 * @param[in] extension The end of the name, like "pes"
 *
 * @return How to show it
 */
screen_file_type_t screen_file_type_find(const char* extension);

#endif // SCREEN_FILE_TYPE_H
