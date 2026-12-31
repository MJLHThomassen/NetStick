#ifndef WEB_PAGE_H
#define WEB_PAGE_H

/**
 * @brief Start the web page of the stick, for its files and settings.
 */
void web_page_start(void);

/**
 * @brief Allow a paired stick to be paired again for the next 5 minutes.
 */
void web_page_allow_pairing(void);

/**
 * @brief Allow one more browser to see and change the files. It has to ask in the next minute.
 */
void web_page_allow_access(void);

#endif // WEB_PAGE_H
