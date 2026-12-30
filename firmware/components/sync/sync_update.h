#ifndef SYNC_UPDATE_H
#define SYNC_UPDATE_H

#include "sync_error.h"

typedef enum sync_update_result_e
{
    SYNC_UPDATE_OK,
    SYNC_UPDATE_FILE_PROBLEM, // some files have a problem that only the user can solve
    SYNC_UPDATE_FAILED,       // the update stopped
} sync_update_result_t;

/**
 * @brief Make the files on the drive the same as on the server.
 *
 * Call storage_take() first.
 *
 * @param[out] error Gets the reason if it doesn't work
 *
 * @return SYNC_UPDATE_OK if everything is up to date
 */
sync_update_result_t sync_update_run(sync_error_t* error);

#endif // SYNC_UPDATE_H
