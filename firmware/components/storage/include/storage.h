#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include <stdint.h>

// The files on the drive. The stick can only change files after storage_take(). Then they are in
// the folder STORAGE_FOLDER, and normal functions like fopen() and rename() work.
//
// Only one task can use the files at a time. If another task uses them, storage_take() and
// storage_borrow() wait until it is done. The task that took or borrowed the drive also has to give
// it back.

#define STORAGE_FOLDER "/store"

/**
 * @brief Open the drive. The stick has the drive until storage_show_to_machine() is called.
 *
 * @return true if the files can be read
 */
bool storage_start(void);

/**
 * @brief Start USB and give the drive to the machine for the first time.
 */
void storage_show_to_machine(void);

/**
 * @brief Check if the drive works.
 *
 * @return true if the files can be read
 */
bool storage_is_ok(void);

/**
 * @brief Check who has the drive.
 *
 * @return true while the stick has the drive, and the machine can't use it
 */
bool storage_is_taken(void);

/**
 * @brief Check if storage_take() and storage_borrow() have to wait.
 *
 * @return true if another task uses the files now
 */
bool storage_is_busy(void);

/**
 * @brief Get how often the stick changed the files. The changes of the machine are not in here, see
 *        usb_drive_get_write_count().
 *
 * @return The number of times that the drive was given back with changes
 */
uint32_t storage_get_change_count(void);

/**
 * @brief Take the drive away from the machine, to change files.
 *
 * @return true if it worked. Call storage_give() when you are done.
 */
bool storage_take(void);

/**
 * @brief Give the drive back to the machine.
 *
 * @param[in] changed true if there are changes. USB then disconnects and connects again, because
 *                    many machines only read the drive again after that.
 */
void storage_give(bool changed);

/**
 * @brief Open the drive to look at the files, while the machine can still use it.
 *
 * The stick can't change files now. If the machine writes at the same time,
 * usb_drive_get_write_count() changes, and what you read can be wrong.
 *
 * @return true if it worked. Call storage_return() when you are done.
 *         false if the machine wrote something in the last seconds.
 */
bool storage_borrow(void);

/**
 * @brief Stop using the drive after storage_borrow().
 */
void storage_return(void);

/**
 * @brief Restart the stick, but not while it changes files on the drive.
 */
void storage_restart_when_safe(void);

#endif // STORAGE_H
