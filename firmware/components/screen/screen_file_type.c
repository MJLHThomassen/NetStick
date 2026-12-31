#include "screen_file_type.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>

/**
 * @brief A kind of file, with all its extensions.
 */
typedef struct kind_s
{
    const char* extensions; // with a space after each one
    screen_file_type_t type;
} kind_t;

static const kind_t KINDS[] = {
    {"jpg jpeg png gif bmp webp heic tif tiff svg ", {SCREEN_ICON_TYPE_PICTURE, SCREEN_COLOR_TEAL}},
    {"pes dst exp jef sew vp3 vip hus shv xxx pec pcs pcm phb phc csd art emb 10o ",
     {SCREEN_ICON_TYPE_EMBROIDERY, SCREEN_COLOR_CLOTH}},
    {"stl gcode bgcode 3mf obj step stp dxf ", {SCREEN_ICON_TYPE_MODEL, SCREEN_COLOR_LIME}},
    {"pdf txt md doc docx odt rtf csv xls xlsx ods ppt pptx ",
     {SCREEN_ICON_TYPE_DOCUMENT, SCREEN_COLOR_PINK}},
    {"mp3 wav flac ogg m4a aac wma mid ", {SCREEN_ICON_TYPE_MUSIC, SCREEN_COLOR_SAND}},
    {"mp4 mov avi mkv webm mpg mpeg ", {SCREEN_ICON_TYPE_VIDEO, SCREEN_COLOR_BLUE}},
};

static const screen_file_type_t OTHER = {SCREEN_ICON_TYPE_OTHER, SCREEN_COLOR_GREY};

/**
 * @brief Check if a list has an extension. Capitals don't matter.
 */
static bool has_extension(const char* list, const char* extension)
{
    size_t length = strlen(extension);

    while (*list != '\0')
    {
        size_t word_length = strcspn(list, " ");
        if (word_length == length && strncasecmp(list, extension, length) == 0)
        {
            return true;
        }
        list += word_length + 1;
    }

    return false;
}

screen_file_type_t screen_file_type_find(const char* extension)
{
    for (size_t i = 0; i < sizeof(KINDS) / sizeof(KINDS[0]); i++)
    {
        if (has_extension(KINDS[i].extensions, extension))
        {
            return KINDS[i].type;
        }
    }

    return OTHER;
}
