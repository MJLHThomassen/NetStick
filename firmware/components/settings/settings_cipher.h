#ifndef SETTINGS_CIPHER_H
#define SETTINGS_CIPHER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Encrypts settings that nobody may read, like the Wi-Fi password.
//
// The key is made from a secret number in the eFuses of the chip. An eFuse can be written only once,
// and the chip doesn't let any software read this number. So a copy of the flash is not enough to
// read the settings. See "Passwords" in firmware/README.md.

// How much longer an encrypted text is.
#define SETTINGS_CIPHER_EXTRA_SIZE 28

/**
 * @brief Get the key, if this chip already has the secret number.
 */
void settings_cipher_start(void);

/**
 * @brief Make the secret number, if this chip doesn't have it yet. This can't be undone.
 *
 * Only call this with Wi-Fi on, because the chip needs it to make good random numbers.
 *
 * @return true if settings can be encrypted now
 */
bool settings_cipher_make_key(void);

/**
 * @brief Check if settings can be encrypted.
 *
 * @return false if the chip has no secret number yet
 */
bool settings_cipher_is_ready(void);

/**
 * @brief Encrypt a text.
 *
 * @param[in] name The name of the setting. The result can't be used for another setting.
 * @param[in] text The text
 * @param[out] data Gets the encrypted text. Has room for its length plus
 *                  SETTINGS_CIPHER_EXTRA_SIZE.
 *
 * @return The number of bytes in data, or 0 if it didn't work
 */
size_t settings_cipher_encrypt(const char* name, const char* text, uint8_t* data);

/**
 * @brief Read an encrypted text.
 *
 * @param[in] name The name of the setting
 * @param[in] data The encrypted text
 * @param[in] data_size The number of bytes in data
 * @param[out] text Gets the text
 * @param[in] text_size Size of text
 *
 * @return false if the data is damaged, or if it comes from another chip
 */
bool settings_cipher_decrypt(
    const char* name, const uint8_t* data, size_t data_size, char* text, size_t text_size
);

#endif // SETTINGS_CIPHER_H
