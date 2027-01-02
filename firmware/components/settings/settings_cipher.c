#include "settings_cipher.h"

#include <string.h>

#include <esp_efuse.h>
#include <esp_hmac.h>
#include <esp_log.h>
#include <esp_random.h>
#include <mbedtls/platform_util.h>
#include <psa/crypto.h>

// The chip has six blocks. We only use these two, so the others always stay free.
#define FIRST_CHOICE  EFUSE_BLK_KEY5
#define SECOND_CHOICE EFUSE_BLK_KEY4 // if writing the first one failed, or something else uses it

#define KEY_SIZE   32
#define NONCE_SIZE 12 // a random number, so that the same text looks different each time
#define TAG_SIZE   16 // shows if somebody changed the data

// Makes sure that other firmware with the same secret number gets another key.
#define KEY_LABEL "NetStick settings"

_Static_assert(SETTINGS_CIPHER_EXTRA_SIZE == NONCE_SIZE + TAG_SIZE, "the sizes must match");

static const char* TAG = "settings";

static psa_key_id_t s_key;
static volatile bool s_is_ready;

/**
 * @brief Make the key for the settings from the secret number in an eFuse block.
 */
static bool load_key(esp_efuse_block_t block)
{
    uint8_t key[KEY_SIZE];
    hmac_key_id_t number = (hmac_key_id_t)(block - EFUSE_BLK_KEY0);
    if (esp_hmac_calculate(number, KEY_LABEL, strlen(KEY_LABEL), key) != ESP_OK)
    {
        return false;
    }

    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_AES);
    psa_set_key_bits(&attributes, KEY_SIZE * 8);
    psa_set_key_algorithm(&attributes, PSA_ALG_GCM);
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_ENCRYPT | PSA_KEY_USAGE_DECRYPT);

    bool ok = psa_crypto_init() == PSA_SUCCESS &&
              psa_import_key(&attributes, key, sizeof(key), &s_key) == PSA_SUCCESS;
    mbedtls_platform_zeroize(key, sizeof(key));
    return ok;
}

/**
 * @brief Find the eFuse block with the secret number.
 */
static bool find_secret(esp_efuse_block_t* block)
{
    return esp_efuse_find_purpose(ESP_EFUSE_KEY_PURPOSE_HMAC_UP, block);
}

/**
 * @brief Write a new secret number in an eFuse block.
 *
 * This only happens if the chip has no secret number yet, so normally it uses one block forever.
 */
static bool write_secret(void)
{
    esp_efuse_block_t block = FIRST_CHOICE;
    if (!esp_efuse_key_block_unused(block))
    {
        block = SECOND_CHOICE;
    }

    if (!esp_efuse_key_block_unused(block))
    {
        ESP_LOGW(TAG, "no room for a key in this chip, so the passwords are not encrypted");
        return false;
    }

    uint8_t secret[KEY_SIZE];
    esp_fill_random(secret, sizeof(secret));

    // This also locks the block, so that software can't read or change it. After a power cut halfway
    // the first block can be lost, and the next start tries the second one.
    esp_err_t result =
        esp_efuse_write_key(block, ESP_EFUSE_KEY_PURPOSE_HMAC_UP, secret, sizeof(secret));
    mbedtls_platform_zeroize(secret, sizeof(secret));

    if (result != ESP_OK)
    {
        ESP_LOGE(TAG, "can't write the key: %s", esp_err_to_name(result));
        return false;
    }

    ESP_LOGI(TAG, "this chip has a key for the passwords now");
    return true;
}

void settings_cipher_start(void)
{
    esp_efuse_block_t block;
    s_is_ready = find_secret(&block) && load_key(block);
}

bool settings_cipher_make_key(void)
{
    static bool s_is_tried; // once per start, because every try can use up a block

    if (s_is_ready || s_is_tried)
    {
        return s_is_ready;
    }
    s_is_tried = true;

    esp_efuse_block_t block;
    if (find_secret(&block) || write_secret())
    {
        settings_cipher_start();
    }

    return s_is_ready;
}

bool settings_cipher_is_ready(void)
{
    return s_is_ready;
}

size_t settings_cipher_encrypt(const char* name, const char* text, uint8_t* data)
{
    if (!s_is_ready)
    {
        return 0;
    }

    // The data is the nonce, then the encrypted text, then the tag.
    esp_fill_random(data, NONCE_SIZE);

    size_t length = 0;
    psa_status_t status = psa_aead_encrypt(
        s_key,
        PSA_ALG_GCM,
        data,
        NONCE_SIZE,
        (const uint8_t*)name,
        strlen(name),
        (const uint8_t*)text,
        strlen(text),
        &data[NONCE_SIZE],
        strlen(text) + TAG_SIZE,
        &length
    );
    return status == PSA_SUCCESS ? NONCE_SIZE + length : 0;
}

bool settings_cipher_decrypt(
    const char* name, const uint8_t* data, size_t data_size, char* text, size_t text_size
)
{
    if (!s_is_ready || data_size < SETTINGS_CIPHER_EXTRA_SIZE ||
        data_size - SETTINGS_CIPHER_EXTRA_SIZE >= text_size)
    {
        return false;
    }

    size_t length = 0;
    psa_status_t status = psa_aead_decrypt(
        s_key,
        PSA_ALG_GCM,
        data,
        NONCE_SIZE,
        (const uint8_t*)name,
        strlen(name),
        &data[NONCE_SIZE],
        data_size - NONCE_SIZE,
        (uint8_t*)text,
        text_size - 1,
        &length
    );
    if (status != PSA_SUCCESS)
    {
        return false;
    }

    text[length] = '\0';
    return true;
}
