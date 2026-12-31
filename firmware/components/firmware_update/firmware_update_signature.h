#ifndef FIRMWARE_UPDATE_SIGNATURE_H
#define FIRMWARE_UPDATE_SIGNATURE_H

#include <stdbool.h>

#include "firmware_update_image.h"

// A signature proves that the firmware comes from NetStick. GitHub makes it with a secret key. The
// stick only has the public key: it can check a signature with that, but nobody can make one.

/**
 * @brief Check the signature. It covers the board, the version, the size and the SHA-256.
 *
 * @param[in] image The firmware
 *
 * @return true if it is right
 */
bool firmware_update_signature_is_right(const firmware_update_image_t* image);

#endif // FIRMWARE_UPDATE_SIGNATURE_H
