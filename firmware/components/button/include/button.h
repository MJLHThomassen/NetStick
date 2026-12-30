#ifndef BUTTON_H
#define BUTTON_H

/**
 * @brief Start to watch the button.
 *
 * A short press syncs now, gives one browser access to the web page, and allows pairing for a few
 * minutes. Holding it for 5 seconds forgets the Wi-Fi network and all browsers.
 */
void button_start(void);

#endif // BUTTON_H
