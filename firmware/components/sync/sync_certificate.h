#ifndef SYNC_CERTIFICATE_H
#define SYNC_CERTIFICATE_H

#include <stdbool.h>

#include "settings.h"

// A certificate proves which server the stick talks to, and HTTPS uses it to encrypt everything.
// A NetStick server makes its own. The stick gets it before pairing and only accepts that one
// after that, so no other device on the network can pretend to be the server.

/**
 * @brief The certificate of a server. Both texts are empty if it has none of its own.
 */
typedef struct sync_certificate_s
{
    char address[SETTINGS_SERVER_SIZE]; // the HTTPS address of the server
    char text[SETTINGS_CERTIFICATE_SIZE];
} sync_certificate_t;

/**
 * @brief Ask a server for its certificate.
 *
 * @param[in] server The address that the user entered
 * @param[out] certificate Gets the certificate
 *
 * @return false if the server didn't answer
 */
bool sync_certificate_get(const char* server, sync_certificate_t* certificate);

#endif // SYNC_CERTIFICATE_H
