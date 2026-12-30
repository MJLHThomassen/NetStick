#ifndef NETWORK_DNS_H
#define NETWORK_DNS_H

/**
 * @brief Answer all DNS questions on the setup network with the address of the stick.
 *
 * DNS turns a name like "example.com" into an IP address. A phone asks for some known name to see
 * if a network works. It gets our page instead, and then it opens the setup page by itself.
 */
void network_dns_start(void);

#endif // NETWORK_DNS_H
