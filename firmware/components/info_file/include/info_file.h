#ifndef INFO_FILE_H
#define INFO_FILE_H

// The file NETSTICK.TXT on the drive. You can open it on a PC to see the firmware version, the
// address and other details of the stick.

/**
 * @brief Write the info file, if it is not right anymore.
 *
 * Call this before storage_show_to_machine(), so the machine sees the right file immediately.
 */
void info_file_prepare(void);

/**
 * @brief Keep the info file up to date. Starts a task.
 *
 * The task only writes the file if something changed after the start, like the address. It waits
 * until the machine doesn't use the drive.
 */
void info_file_start(void);

#endif // INFO_FILE_H
