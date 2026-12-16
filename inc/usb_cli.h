#pragma once

#include "sdk_config.h"

#if ESTC_USB_CLI_ENABLED

void usb_cli_init(void);


void usb_cli_start(void);


void usb_cli_process(void);

void usb_cli_print(const char *format, ...);

#else

static inline void usb_cli_init(void)
{
}

static inline void usb_cli_start(void)
{
}

static inline void usb_cli_process(void)
{
}

#endif
