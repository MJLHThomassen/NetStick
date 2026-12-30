#include "sync_error.h"

#include <stdarg.h>
#include <stdio.h>

void sync_error_set(sync_error_t* error, const char* format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(error->message, sizeof(error->message), format, arguments);
    va_end(arguments);
}

void sync_error_set_write_failed(sync_error_t* error)
{
    sync_error_set(error, "The stick can't write to its drive.");
}
