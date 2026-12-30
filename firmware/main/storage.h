#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STORAGE_MOUNT "/store"

/**
 * Open the drive: the SD card if there is one, otherwise the internal flash.
 * The stick has the drive until storage_start_usb() is called.
 * @return true if the drive can be read
 */
bool storage_init(void);

/** Show the drive to the machine. */
void storage_start_usb(void);

/** @return true if the drive can be read */
bool storage_ok(void);

/** @return "SD card" or "Internal flash" */
const char *storage_name(void);

/** @return true if a machine or PC is connected */
bool storage_host_connected(void);

/** @return Milliseconds since the machine last used the drive */
int64_t storage_idle_ms(void);

/** @return true while the stick has the drive and the machine can't use it */
bool storage_taken(void);

/**
 * Take the drive away from the machine and mount it at STORAGE_MOUNT.
 * @return true if it worked. Call storage_give() when you are done.
 */
bool storage_take(void);

/** Give the drive back. Reconnects USB if there are changes, so the machine reads the drive again. */
void storage_give(bool changed);

/**
 * Mount the drive to look at the files, while the machine can still use it. Nothing can be written.
 * If the machine writes at the same time, storage_writes() changes and what you read can be wrong.
 * @return false if the machine wrote something in the last seconds. Call storage_return() when you are done.
 */
bool storage_borrow(void);

/** Stop using the drive after storage_borrow(). */
void storage_return(void);

/** @return How many times the machine has written to the drive */
uint32_t storage_writes(void);

/**
 * Receives a file.
 * @param path Path from the top of the drive, like "Flowers/Tulip.pes"
 * @return false to stop
 */
typedef bool (*storage_found_t)(void *arg, const char *path, uint32_t size);

/**
 * List all files on the drive, except hidden files and the stick's own files.
 * @return false if it stopped early
 */
bool storage_list(storage_found_t found, void *arg);

/** Get the size and free space. Only works while the stick has the drive. */
void storage_space(uint64_t *total, uint64_t *free);

/** Hide a file in the top folder. Only works while the stick has the drive. */
void storage_hide(const char *name);

/**
 * Get the short name that FAT keeps for a file or folder with a long name, like "TULIP~1.PES".
 * @return false if there is no short name
 */
bool storage_short_name(const char *path, char *name, size_t size);

/**
 * Remove a file that points to the same data as another file, without losing the data.
 * A power cut during a rename can leave the old and the new name behind. Deleting one of them the
 * normal way would destroy the other.
 * @return true if both files existed and had the same data
 */
bool storage_remove_twin(const char *keep, const char *twin);
