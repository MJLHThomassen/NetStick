#include "sync_retry.h"

#include <stdint.h>
#include <string.h>

#include <esp_timer.h>

#include "sync_list.h"

#define US_PER_SECOND 1000000LL
#define MIN_WAIT_S    30
#define MAX_WAIT_S    600
#define USER_WAIT_S   (6 * 3600)

static char s_failed_revision[SYNC_LIST_REVISION_SIZE];
static int s_wait_s;
static volatile int64_t s_retry_at_us;

bool sync_retry_is_allowed(const char* revision)
{
    bool has_failed = strcmp(revision, s_failed_revision) == 0;
    return !has_failed || esp_timer_get_time() >= s_retry_at_us;
}

void sync_retry_add_failure(const char* revision, bool needs_user)
{
    bool failed_before = strcmp(revision, s_failed_revision) == 0;

    if (!failed_before)
    {
        strlcpy(s_failed_revision, revision, sizeof(s_failed_revision));
        s_wait_s = MIN_WAIT_S;
    }
    else if (s_wait_s < MAX_WAIT_S)
    {
        s_wait_s *= 2; // wait longer after every failure
    }

    int wait_s = needs_user ? USER_WAIT_S : s_wait_s;
    s_retry_at_us = esp_timer_get_time() + wait_s * US_PER_SECOND;
}

void sync_retry_clear(void)
{
    s_failed_revision[0] = '\0';
}

void sync_retry_allow_now(void)
{
    s_retry_at_us = 0;
}
