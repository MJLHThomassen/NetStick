// Settings for TinyUSB. It only has to be a USB drive.
#pragma once

#define CFG_TUSB_OS           OPT_OS_FREERTOS
#define CFG_TUD_ENABLED       1
#define CFG_TUD_MAX_SPEED     OPT_MODE_FULL_SPEED
#define CFG_TUD_ENDPOINT0_SIZE 64
#define CFG_TUD_MSC           1
#define CFG_TUD_MSC_BUFSIZE   4096
