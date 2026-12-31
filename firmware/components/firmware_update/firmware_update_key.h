#ifndef FIRMWARE_UPDATE_KEY_H
#define FIRMWARE_UPDATE_KEY_H

// The public key that belongs to the secret FIRMWARE_SIGNING_KEY on GitHub, as base64.
// tools/sign.mjs shows it. If this changes, sticks with the old key need the cable once.
// clang-format off: tools/sign.mjs needs it on one line
#define FIRMWARE_UPDATE_KEY "BOjs7vdioGX1Rhj0DHfQIJhCF+L1TiHv3eNfCST7Xx4AIbfiPFIFBem6Nwpbtz7bfVSi5VcCIlN1zIEjQUSMy9I="
// clang-format on

#endif // FIRMWARE_UPDATE_KEY_H
