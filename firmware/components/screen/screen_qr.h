#ifndef SCREEN_QR_H
#define SCREEN_QR_H

// The size of a QR code. A code can't be larger, because phones need a white edge around it.
#define SCREEN_QR_LARGE 75
#define SCREEN_QR_SMALL 72 // leaves room for the time bar

/**
 * @brief Draw a QR code in the top left corner, on white.
 *
 * @param[in] text The text in the code. Capitals make a code with larger blocks.
 * @param[in] size The width in pixels
 */
void screen_qr_draw(const char* text, int size);

#endif // SCREEN_QR_H
