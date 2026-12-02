/*
 * Copyright 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef APP_USB_H
#define APP_USB_H
#include <stdbool.h>
#include <stdint.h>
typedef struct
{
    uint32_t reports;
    uint32_t dropped;
    uint32_t usbErrors;
    uint32_t sessions;
} app_usb_stats_t;
extern app_usb_stats_t g_usbStats[2];
bool APP_USB_Init(void);
void APP_USB_Service(uint8_t channel);
#endif