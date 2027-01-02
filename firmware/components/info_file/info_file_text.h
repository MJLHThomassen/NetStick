#ifndef INFO_FILE_TEXT_H
#define INFO_FILE_TEXT_H

// The first line of the file. A file that starts with something else belongs to the user.
#define INFO_FILE_TITLE "NetStick information"

// Room for the whole text.
#define INFO_FILE_TEXT_SIZE 1024

/**
 * @brief Write everything that the info file shows.
 *
 * Everybody with the stick can read the file. So there are no passwords in it, and also not the name
 * of the Wi-Fi network or the address of the server.
 *
 * @param[out] text Gets the text
 */
void info_file_text_write(char text[INFO_FILE_TEXT_SIZE]);

#endif // INFO_FILE_TEXT_H
