#ifndef SETTINGS_FLASHED_H
#define SETTINGS_FLASHED_H

// The dashboard can put its address, its certificate and a pairing code on the stick, together with
// the firmware. It writes them as JSON in the partition "server":
//
//   {"server": "https://192.168.1.10:7843", "certificate": "...", "code": "...", "name": "..."}

/**
 * @brief Move the server from the partition "server" to the settings. Call this after
 * settings_start().
 *
 * Does nothing if the stick already has a server.
 */
void settings_flashed_use(void);

#endif // SETTINGS_FLASHED_H
