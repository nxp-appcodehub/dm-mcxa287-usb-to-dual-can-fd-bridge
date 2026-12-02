/*
 * Copyright 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "app.h"
#include "app_can.h"
#include "app_usb.h"
#include "board.h"
#include "fsl_debug_console.h"

static volatile uint32_t s_milliseconds;

/*
- function: SysTick_Handler
- brief Maintain the application's wrapping millisecond counter.
- Invoked by the SysTick interrupt configured at 1 kHz in main; used for CAN elapsed-time checks.
- param None.
- return None.
*/
void SysTick_Handler(void)
{
    ++s_milliseconds;
}

/*
- function: main
- brief Initialize board hardware and run the bare-metal dual USB-to-CAN bridge.
- Sets up SysTick, CAN and USB, then services both channels repeatedly without an RTOS.
- Initialization failure prints a debug message and waits indefinitely.
- param None.
- return Does not return; the service loop or initialization-failure wait runs indefinitely.
*/
int main(void)
{
    BOARD_InitHardware();
    SystemCoreClockUpdate();
    if (SysTick_Config(SystemCoreClock / 1000U) != 0U || !APP_CAN_Init() || !APP_USB_Init())
    {
        PRINTF("USB dual CAN initialization failed\r\n");
        for (;;)
            __WFI();
    }
    PRINTF("USB CDC0 <-> CAN0, CDC1 <-> CAN1, bare metal\r\n");
    for (;;)
    {
        for (uint8_t channel = 0U; channel < APP_CAN_COUNT; ++channel)
        {
            APP_CAN_Service(channel, s_milliseconds);
            APP_USB_Service(channel);
        }
    }
}