/*
 * Copyright 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef APP_BRIDGE_H
#define APP_BRIDGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define APP_BRIDGE_LINE_MAX 140U
#define APP_BRIDGE_REPORT_MAX 144U

typedef enum
{
    APP_RESULT_OK,
    APP_RESULT_BUSY,
    APP_RESULT_INVALID
} app_result_t;

typedef struct
{
    uint32_t bitRate;
    uint32_t bitRateFD;
    bool fdEnable;
    bool txExtended;
    uint16_t dataSamplePoint; /* permille; 0 selects the firmware default */
} app_can_config_t;

typedef struct
{
    uint32_t id;
    bool extended;
    bool fd;
    uint8_t dlc;
    uint8_t len;
    uint8_t data[64];
} app_can_frame_t;

typedef struct
{
    app_result_t (*configure)(uint8_t channel, const app_can_config_t *config);
    app_result_t (*send)(uint8_t channel, const app_can_frame_t *frame);
} app_bridge_ops_t;

typedef struct
{
    uint8_t channel;
    uint16_t length;
    bool dropping;
    bool pending;
    char line[APP_BRIDGE_LINE_MAX];
    const app_bridge_ops_t *ops;
    uint32_t accepted;
    uint32_t rejected;
    bool identifyRequested;
} app_bridge_port_t;

uint8_t APP_BRIDGE_DlcToLength(uint8_t dlc);
void APP_BRIDGE_Init(app_bridge_port_t *port, uint8_t channel, const app_bridge_ops_t *ops);
void APP_BRIDGE_Reset(app_bridge_port_t *port);
bool APP_BRIDGE_Service(app_bridge_port_t *port);
size_t APP_BRIDGE_FeedFromUsb(app_bridge_port_t *port, const uint8_t *data, size_t length);
size_t APP_BRIDGE_Format(const app_can_frame_t *frame, uint8_t report[APP_BRIDGE_REPORT_MAX]);
size_t APP_BRIDGE_FormatIdentity(uint8_t channel, uint8_t report[APP_BRIDGE_REPORT_MAX]);

#endif