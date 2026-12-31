#include "screen_signal.h"

#define GOOD_DBM (-60)
#define FAIR_DBM (-72)

int screen_signal_get_arcs(int signal_dbm)
{
    if (signal_dbm >= GOOD_DBM)
    {
        return 3;
    }

    return signal_dbm >= FAIR_DBM ? 2 : 1;
}
