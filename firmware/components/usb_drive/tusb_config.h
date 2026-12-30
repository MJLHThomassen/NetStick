#ifndef TUSB_CONFIG_H
#define TUSB_CONFIG_H

// Settings for TinyUSB, the USB library. It looks for a file with this name.
// The stick only has to be a USB drive.

#define CFG_TUSB_OS            OPT_OS_FREERTOS
#define CFG_TUD_ENABLED        1
#define CFG_TUD_MAX_SPEED      OPT_MODE_FULL_SPEED
#define CFG_TUD_ENDPOINT0_SIZE 64
#define CFG_TUD_MSC            1
#define CFG_TUD_MSC_BUFSIZE    4096

#endif // TUSB_CONFIG_H
