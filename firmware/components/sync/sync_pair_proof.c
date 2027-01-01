#include "sync_pair_proof.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <esp_random.h>
#include <psa/crypto.h>

#include "settings.h"

#define ROUNDS       10000 // the server uses the same number
#define NONCE_BYTES  16
#define MESSAGE_SIZE (SYNC_PAIR_PROOF_TEXT_SIZE + SETTINGS_TOKEN_SIZE + 32)

/**
 * @brief Write bytes as text, like "9b1d". The text needs room for two letters per byte and a '\0'.
 */
static void write_hex(const uint8_t* bytes, size_t count, char* text)
{
    for (size_t i = 0; i < count; i++)
    {
        snprintf(&text[i * 2], 3, "%02x", bytes[i]);
    }
}

static bool hash_text(const char* text, char hash[SYNC_PAIR_PROOF_TEXT_SIZE])
{
    uint8_t bytes[SYNC_PAIR_PROOF_HASH_SIZE];
    size_t size = 0;
    bool ok = psa_hash_compute(
                  PSA_ALG_SHA_256, (const uint8_t*)text, strlen(text), bytes, sizeof(bytes), &size
              ) == PSA_SUCCESS;
    write_hex(bytes, sizeof(bytes), hash);
    return ok;
}

/**
 * @brief Get the SHA-256 of a code. Spaces, dashes and small letters don't matter.
 */
static bool hash_code(const char* code, char hash[SYNC_PAIR_PROOF_TEXT_SIZE])
{
    char clean[SETTINGS_CODE_SIZE];
    size_t length = 0;

    for (; *code != '\0' && length < sizeof(clean) - 1; code++)
    {
        if (isalnum((unsigned char)*code))
        {
            clean[length] = (char)toupper((unsigned char)*code);
            length++;
        }
    }

    clean[length] = '\0';
    return hash_text(clean, hash);
}

/**
 * @brief Make the key from the code. This method, PBKDF2, is made to be slow.
 */
static bool make_key(const char* code_hash, const char* nonce, uint8_t* key)
{
    psa_key_derivation_operation_t operation = PSA_KEY_DERIVATION_OPERATION_INIT;

    bool ok =
        psa_key_derivation_setup(&operation, PSA_ALG_PBKDF2_HMAC(PSA_ALG_SHA_256)) == PSA_SUCCESS &&
        psa_key_derivation_input_integer(&operation, PSA_KEY_DERIVATION_INPUT_COST, ROUNDS) ==
            PSA_SUCCESS &&
        psa_key_derivation_input_bytes(
            &operation, PSA_KEY_DERIVATION_INPUT_SALT, (const uint8_t*)nonce, strlen(nonce)
        ) == PSA_SUCCESS &&
        psa_key_derivation_input_bytes(
            &operation,
            PSA_KEY_DERIVATION_INPUT_PASSWORD,
            (const uint8_t*)code_hash,
            strlen(code_hash)
        ) == PSA_SUCCESS &&
        psa_key_derivation_output_bytes(&operation, key, SYNC_PAIR_PROOF_HASH_SIZE) == PSA_SUCCESS;

    psa_key_derivation_abort(&operation); // frees the memory
    return ok;
}

/**
 * @brief Make a proof that only somebody with the key can make.
 *
 * @param[in] who "stick" or "server", so that one can't be used as the other
 */
static bool make_proof(
    const sync_pair_proof_t* proof,
    const char* who,
    const char* token,
    char text[SYNC_PAIR_PROOF_TEXT_SIZE]
)
{
    char message[MESSAGE_SIZE];
    int length = snprintf(
        message, sizeof(message), "netstick-%s\n%s\n%s", who, proof->certificate_hash, token
    );
    if (length >= (int)sizeof(message))
    {
        return false;
    }

    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
    psa_set_key_algorithm(&attributes, PSA_ALG_HMAC(PSA_ALG_SHA_256));
    psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);

    psa_key_id_t key;
    if (psa_import_key(&attributes, proof->key, sizeof(proof->key), &key) != PSA_SUCCESS)
    {
        return false;
    }

    uint8_t bytes[SYNC_PAIR_PROOF_HASH_SIZE];
    size_t size = 0;
    bool ok = psa_mac_compute(
                  key,
                  PSA_ALG_HMAC(PSA_ALG_SHA_256),
                  (const uint8_t*)message,
                  (size_t)length,
                  bytes,
                  sizeof(bytes),
                  &size
              ) == PSA_SUCCESS;
    psa_destroy_key(key);
    write_hex(bytes, sizeof(bytes), text);
    return ok;
}

bool sync_pair_proof_start(const char* code, const char* certificate, sync_pair_proof_t* proof)
{
    memset(proof, 0, sizeof(*proof));

    uint8_t nonce[NONCE_BYTES];
    esp_fill_random(nonce, sizeof(nonce));
    write_hex(nonce, sizeof(nonce), proof->nonce);

    char code_hash[SYNC_PAIR_PROOF_TEXT_SIZE];
    return psa_crypto_init() == PSA_SUCCESS && hash_code(code, code_hash) &&
           (certificate[0] == '\0' || hash_text(certificate, proof->certificate_hash)) &&
           make_key(code_hash, proof->nonce, proof->key);
}

bool sync_pair_proof_make(const sync_pair_proof_t* proof, char text[SYNC_PAIR_PROOF_TEXT_SIZE])
{
    return make_proof(proof, "stick", "", text);
}

bool sync_pair_proof_is_right(const sync_pair_proof_t* proof, const char* token, const char* text)
{
    char expected[SYNC_PAIR_PROOF_TEXT_SIZE];
    return make_proof(proof, "server", token, expected) && strcmp(text, expected) == 0;
}
