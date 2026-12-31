#include "server_client_clock.h"

#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

#define MAX_DIFFERENCE_S 60

void server_client_clock_set(const char* date)
{
    struct tm parts = {0};
    if (strptime(date, "%a, %d %b %Y %H:%M:%S", &parts) == NULL)
    {
        return;
    }

    // The stick has no time zone, so mktime() uses GMT, just like the header.
    time_t server_time = mktime(&parts);

    if (llabs((long long)server_time - time(NULL)) > MAX_DIFFERENCE_S)
    {
        const struct timeval now = {.tv_sec = server_time};
        settimeofday(&now, NULL);
    }
}
