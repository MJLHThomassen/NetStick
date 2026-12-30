#include "sync_move_folder.h"

#include <dirent.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "sync_move.h"
#include "sync_remove.h"

/**
 * @brief The paths of the file or folder that is moved now.
 */
typedef struct move_paths_s
{
    char old_path[SYNC_MOVE_PATH_SIZE];
    char new_path[SYNC_MOVE_PATH_SIZE];
} move_paths_t;

/**
 * @brief Add a name to the end of a path.
 *
 * @return false if it doesn't fit
 */
static bool add_name(char* path, const char* name)
{
    size_t length = strlen(path);
    size_t room = SYNC_MOVE_PATH_SIZE - length;
    return (size_t)snprintf(&path[length], room, "/%s", name) < room;
}

/**
 * @brief Add the name of the first file or folder in the old folder to both paths.
 *
 * @param[in,out] paths The paths of the old and the new folder
 * @param[out] is_empty Gets true if there is nothing in the old folder
 *
 * @return false if the folder can't be read, or if a path is too long
 */
static bool add_first_name(move_paths_t* paths, bool* is_empty)
{
    DIR* folder = opendir(paths->old_path);
    if (folder == NULL)
    {
        return false;
    }

    const struct dirent* entry = readdir(folder);
    *is_empty = entry == NULL;
    bool ok = *is_empty || (add_name(paths->old_path, entry->d_name) &&
                            add_name(paths->new_path, entry->d_name));
    closedir(folder);
    return ok;
}

/**
 * @brief Move everything to a new folder, and remove the old one.
 *
 * This function calls itself for every folder that it finds.
 *
 * @param[in,out] paths The paths of the old and the new folder. They are the same again afterwards.
 */
static bool move_folder(move_paths_t* paths)
{
    if (mkdir(paths->new_path, 0777) != 0)
    {
        return false;
    }

    const size_t old_length = strlen(paths->old_path);
    const size_t new_length = strlen(paths->new_path);
    bool is_empty = false;
    bool ok = add_first_name(paths, &is_empty);

    while (ok && !is_empty)
    {
        struct stat info;
        ok = stat(paths->old_path, &info) == 0 &&
             (S_ISDIR(info.st_mode) ? move_folder(paths)
                                    : sync_move_path(paths->old_path, paths->new_path));

        paths->old_path[old_length] = '\0';
        paths->new_path[new_length] = '\0';
        ok = ok && add_first_name(paths, &is_empty);
    }

    return ok && sync_remove_path(paths->old_path);
}

bool sync_move_folder(const char* old_path, const char* new_path)
{
    move_paths_t* paths = malloc(sizeof(*paths));
    if (paths == NULL)
    {
        return false;
    }

    strlcpy(paths->old_path, old_path, sizeof(paths->old_path));
    strlcpy(paths->new_path, new_path, sizeof(paths->new_path));
    bool ok = move_folder(paths);
    free(paths);
    return ok;
}
