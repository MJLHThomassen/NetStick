#ifndef SYNC_REPORT_H
#define SYNC_REPORT_H

#include <stdbool.h>

// Tells the server how the stick is doing. The dashboard shows this.

/**
 * @brief Send a report with the next sync_report_send_if_needed().
 */
void sync_report_request(void);

/**
 * @brief Tell the server that everything is up to date, if it doesn't know that yet.
 */
void sync_report_send_if_needed(void);

/**
 * @brief Tell the server how the stick is doing.
 *
 * @param[in] problem A message for the user, or NULL if everything is up to date
 *
 * @return true if the server got it
 */
bool sync_report_send(const char* problem);

/**
 * @brief Read the size of the drive and the free space, for the next report.
 *
 * Call this while the stick has the drive.
 */
void sync_report_update_space(void);

#endif // SYNC_REPORT_H
