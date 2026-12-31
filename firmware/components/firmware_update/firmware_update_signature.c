#include "firmware_update_signature.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <mbedtls/base64.h>
#include <psa/crypto.h>
#include <sdkconfig.h>

#include "firmware_update_key.h"

#define PUBLIC_KEY_SIZE 65 // the number 4, and two numbers of 32 bytes
#define SIGNATURE_SIZE  64 // two numbers of 32 bytes
#define KEY_BITS        256
#define TEXT_SIZE       192

/**
 * @brief Turn base64 into bytes.
 *
 * @return false if it doesn't have exactly this number of bytes
 */
static bool decode(const char* text, uint8_t* bytes, size_t size)
{
    size_t length = 0;
    return mbedtls_base64_decode(bytes, size, &length, (const unsigned char*)text, strlen(text)) ==
               0 &&
           length == size;
}

/**
 * @brief Give the public key to the crypto library.
 */
static bool open_key(psa_key_id_t* key)
{
    uint8_t bytes[PUBLIC_KEY_SIZE];
    if (!decode(FIRMWARE_UPDATE_KEY, bytes, sizeof(bytes)) || psa_crypto_init() != PSA_SUCCESS)
    {
        return false;
    }

    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_ECC_PUBLIC_KEY(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attributes, KEY_BITS);
    psa_set_key_algorithm(&attributes, PSA_ALG_ECDSA(PSA_ALG_SHA_256));
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_VERIFY_MESSAGE);
    return psa_import_key(&attributes, bytes, sizeof(bytes), key) == PSA_SUCCESS;
}

bool firmware_update_signature_is_right(const firmware_update_image_t* image)
{
    // tools/sign.mjs signs the same text.
    char text[TEXT_SIZE];
    int length = snprintf(
        text,
        sizeof(text),
        "netstick-firmware\n%s\n%s\n%" PRIu32 "\n%s\n",
        CONFIG_NETSTICK_BOARD_ID,
        image->version,
        image->size,
        image->sha
    );

    uint8_t signature[SIGNATURE_SIZE];
    psa_key_id_t key;
    if (length >= (int)sizeof(text) || !decode(image->signature, signature, sizeof(signature)) ||
        !open_key(&key))
    {
        return false;
    }

    psa_status_t result = psa_verify_message(
        key,
        PSA_ALG_ECDSA(PSA_ALG_SHA_256),
        (const uint8_t*)text,
        (size_t)length,
        signature,
        sizeof(signature)
    );
    psa_destroy_key(key);
    return result == PSA_SUCCESS;
}
