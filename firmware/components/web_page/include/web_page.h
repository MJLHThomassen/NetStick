#ifndef WEB_PAGE_H
#define WEB_PAGE_H

/**
 * @brief Start the web page of the stick, for Wi-Fi and pairing.
 */
void web_page_start(void);

/**
 * @brief Allow a paired stick to be paired again for the next 5 minutes.
 */
void web_page_allow_pairing(void);

#endif // WEB_PAGE_H
