/*
 * Copyright 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef APP_CAN_H
#define APP_CAN_H

#include "app_bridge.h"

#define APP_CAN_COUNT 2U

typedef struct
{
    volatile uint32_t rxFrames;
    volatile uint32_t rxDropped;
    volatile uint32_t rxOverflow;
    volatile uint32_t txFrames;
    volatile uint32_t txTimeout;
    volatile uint32_t errors;
    volatile uint32_t lastError;
    volatile uint32_t busOff;
} app_can_stats_t;

extern app_can_stats_t g_canStats[APP_CAN_COUNT];
struct _flexcan_timing_config;
bool APP_CAN_CalculateTiming(uint32_t bitRate, uint32_t bitRateFD, uint32_t samplePoint, uint32_t clock,
                             struct _flexcan_timing_config *timing);
bool APP_CAN_Init(void);
app_result_t APP_CAN_Configure(uint8_t channel, const app_can_config_t *config);
app_result_t APP_CAN_Send(uint8_t channel, const app_can_frame_t *frame);
bool APP_CAN_Poll(uint8_t channel, app_can_frame_t *frame);
void APP_CAN_Service(uint8_t channel, uint32_t milliseconds);
void APP_CAN_ResetSession(uint8_t channel);

#endif