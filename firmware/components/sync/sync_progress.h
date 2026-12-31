#ifndef SYNC_PROGRESS_H
#define SYNC_PROGRESS_H

#include "sync_list.h"

/**
 * @brief Tell the server how much the stick is going to download.
 *
 * The dashboard uses this to show the progress. The server counts the downloads itself, so this is
 * only needed once for every update. Call it after sync_manifest_download().
 *
 * @param[in] list The synced files
 */
void sync_progress_send(const sync_list_t* list);

#endif // SYNC_PROGRESS_H
