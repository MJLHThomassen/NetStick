#ifndef SCREEN_FILES_H
#define SCREEN_FILES_H

#include <stdbool.h>

#define SCREEN_FILES_TEXT_SIZE 128
#define SCREEN_FILES_DATE_SIZE 16

/**
 * @brief The files on the drive, for the screen.
 */
typedef struct screen_files_s
{
    int count;                           // all files, without hidden files
    char name[SCREEN_FILES_TEXT_SIZE];   // of the newest file, like "Tulip.pes"
    char folder[SCREEN_FILES_TEXT_SIZE]; // of the newest file, or "" for the top folder
    char date[SCREEN_FILES_DATE_SIZE];   // of the newest file, like "30 Dec 2026", or "" if unknown
} screen_files_t;

/**
 * @brief Start to look at the drive in the background, every time that its files change.
 */
void screen_files_start(void);

/**
 * @brief Get what was found on the drive.
 *
 * @param[out] files Gets the result. The count is 0 if there are no files, or if this is not known
 *                   yet.
 */
void screen_files_get(screen_files_t* files);

#endif // SCREEN_FILES_H
