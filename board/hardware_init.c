/*
 * Copyright 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */
/*${header:start}*/
#include "pin_mux.h"
#include "clock_config.h"
#include "board.h"
#include "fsl_gpio.h"
#include "fsl_port.h"
/*${header:end}*/

/*${function:start}*/
void BOARD_InitCANClock(uint8_t channel)
{
    assert(channel < 2U);
    if (channel == 0U)
    {
        CLOCK_SetClockDiv(kCLOCK_DivFLEXCAN0, BOARD_CAN_CLOCK_DIVIDER);
        CLOCK_AttachClk(kPll1ClkDiv_to_FLEXCAN0);
        CLOCK_EnableClock(kCLOCK_GateFLEXCAN0);
    }
    else
    {
        CLOCK_SetClockDiv(kCLOCK_DivFLEXCAN1, BOARD_CAN_CLOCK_DIVIDER);
        CLOCK_AttachClk(kPll1ClkDiv_to_FLEXCAN1);
        CLOCK_EnableClock(kCLOCK_GateFLEXCAN1);
    }
}

/* Measured on hardware: mux 6 feeds FlexCAN undivided PLL1, not PLL1CLKDIV as the SDK getter assumes. */
uint32_t BOARD_GetCANClockHz(uint8_t channel)
{
    assert(channel < 2U);
    uint32_t select = channel == 0U ? MRCC0->MRCC_FLEXCAN0_CLKSEL : MRCC0->MRCC_FLEXCAN1_CLKSEL;
    uint32_t divider = channel == 0U ? MRCC0->MRCC_FLEXCAN0_CLKDIV : MRCC0->MRCC_FLEXCAN1_CLKDIV;
    if (select != 6U || (divider & (1UL << 30U)) != 0U)
        return 0U;
    return CLOCK_GetFreq(kCLOCK_Pll1Clk) / ((divider & 0xFFU) + 1U);
}

void BOARD_InitHardware(void)
{
    BOARD_InitDEBUG_UARTPins();
    BOARD_InitCANPins();
    BOARD_InitBootClocks();
    BOARD_InitDebugConsole();

    CLOCK_EnableClock(kCLOCK_GatePORT2);
    CLOCK_EnableClock(kCLOCK_GateGPIO2);
    RESET_ReleasePeripheralReset(kPORT2_RST_SHIFT_RSTn);
    RESET_ReleasePeripheralReset(kGPIO2_RST_SHIFT_RSTn);
    RESET_ReleasePeripheralReset(kFLEXCAN1_RST_SHIFT_RSTn);
    const port_pin_config_t can1Pin = {
        .pullSelect = kPORT_PullDisable,
        .mux = kPORT_MuxAlt11,
        .inputBuffer = kPORT_InputBufferEnable,
    };
    PORT_SetPinConfig(PORT1, 17U, &can1Pin);
    PORT_SetPinConfig(PORT1, 16U, &can1Pin);
    const port_pin_config_t modePin = {
        .pullSelect = kPORT_PullDisable,
        .mux = kPORT_MuxAsGpio,
        .inputBuffer = kPORT_InputBufferEnable,
    };
    const gpio_pin_config_t modeOutput = {kGPIO_DigitalOutput, 0U};
    GPIO_PinInit(GPIO2, 28U, &modeOutput);
    GPIO_PinInit(GPIO2, 29U, &modeOutput);
    PORT_SetPinConfig(PORT2, 28U, &modePin);
    PORT_SetPinConfig(PORT2, 29U, &modePin);

    BOARD_InitCANClock(0U);
    BOARD_InitCANClock(1U);
}
/*${function:end}*/
