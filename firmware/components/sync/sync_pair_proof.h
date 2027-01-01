#ifndef SYNC_PAIR_PROOF_H
#define SYNC_PAIR_PROOF_H

#include <stdbool.h>
#include <stdint.h>

// Proves that the stick and the server know the same pairing code, without sending the code.
//
// The proof includes the certificate that the stick got. Somebody who pretends to be the server has
// another certificate and doesn't know the code, so their proof is wrong. This is how the stick knows
// that it has the right certificate. The server does the same in server/src/pairing.ts.

#define SYNC_PAIR_PROOF_HASH_SIZE  32 // bytes of a SHA-256
#define SYNC_PAIR_PROOF_TEXT_SIZE  65 // the same as text, plus the '\0'
#define SYNC_PAIR_PROOF_NONCE_SIZE 33

/**
 * @brief What both sides use to make their proof.
 */
typedef struct sync_pair_proof_s
{
    char nonce[SYNC_PAIR_PROOF_NONCE_SIZE]; // a random text that is different for every try
    uint8_t key[SYNC_PAIR_PROOF_HASH_SIZE]; // made from the code and the nonce. It must stay secret
    char certificate_hash[SYNC_PAIR_PROOF_TEXT_SIZE]; // empty without a certificate
} sync_pair_proof_t;

/**
 * @brief Get ready to pair. This takes about a second, to make guessing the code slow.
 *
 * @param[in] code The pairing code, as the user typed it
 * @param[in] certificate The server's own certificate, or an empty text
 * @param[out] proof Gets what the other functions need
 *
 * @return false if it failed
 */
bool sync_pair_proof_start(const char* code, const char* certificate, sync_pair_proof_t* proof);

/**
 * @brief Make the proof of the stick.
 *
 * @param[in] proof From sync_pair_proof_start()
 * @param[out] text Gets the proof
 *
 * @return false if it failed
 */
bool sync_pair_proof_make(const sync_pair_proof_t* proof, char text[SYNC_PAIR_PROOF_TEXT_SIZE]);

/**
 * @brief Check the proof of the server.
 *
 * @param[in] proof From sync_pair_proof_start()
 * @param[in] token The token from the server
 * @param[in] text The proof from the server
 *
 * @return true if the server knows the code and has the same certificate
 */
bool sync_pair_proof_is_right(const sync_pair_proof_t* proof, const char* token, const char* text);

#endif // SYNC_PAIR_PROOF_H
