/*
 * Copyright 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "app_can.h"
#include "board.h"
#include "fsl_clock.h"
#include "fsl_flexcan.h"
#include "fsl_debug_console.h"
#include <string.h>

#define APP_CAN_RX_CAPACITY 32U
#define APP_CAN_TX_CAPACITY 16U
#define APP_CAN_TX_TIMEOUT_MS 1000U
#ifndef APP_CAN_USE_LOOPBACK
#define APP_CAN_USE_LOOPBACK 0
#endif

typedef struct
{
    CAN_Type *base;
    flexcan_handle_t handle;
    app_can_config_t config;
    flexcan_fd_frame_t receive[2];
    flexcan_fd_frame_t transmit;
    app_can_frame_t rxQueue[APP_CAN_RX_CAPACITY];
    app_can_frame_t txQueue[APP_CAN_TX_CAPACITY];
    volatile uint32_t rxHead;
    volatile uint32_t rxTail;
    uint32_t txHead;
    uint32_t txTail;
    uint32_t txStarted;
    volatile bool txDone;
    bool txActive;
    bool wasBusOff;
    bool initialized;
    uint8_t channel;
} app_can_port_t;

static app_can_port_t s_ports[APP_CAN_COUNT];
static const IRQn_Type s_irqs[APP_CAN_COUNT] = {CAN0_IRQn, CAN1_IRQn};
static const uint8_t s_rxMailbox[2] = {0U, 2U};
app_can_stats_t g_canStats[APP_CAN_COUNT];

/*
- function: APP_CAN_Report
- brief Print one channel's configuration, registers and diagnostic counters.
- Uses the blocking debug UART; call outside interrupts and not for throughput measurements.
- param channel : Initialized physical CAN channel index, 0 or 1.
- param reason : Valid NUL-terminated label identifying the diagnostic event.
- return None.
*/
static void APP_CAN_Report(uint8_t channel, const char *reason)
{
    app_can_port_t *port = &s_ports[channel];
    app_can_stats_t *stats = &g_canStats[channel];
    PRINTF("CAN%u %s: clk=%u arb=%u data=%u FD=%u dsp=%u\r\n", channel, reason,
        BOARD_GetCANClockHz(channel), port->config.bitRate, port->config.bitRateFD,
        port->config.fdEnable ? 1U : 0U, port->config.dataSamplePoint);
    PRINTF("CAN%u regs: MCR=%08X CTRL2=%08X EPRS=%08X ENCBT=%08X EDCBT=%08X ETDC=%08X\r\n",
        channel, port->base->MCR, port->base->CTRL2, port->base->EPRS,
        port->base->ENCBT, port->base->EDCBT, port->base->ETDC);
    PRINTF("CAN%u status: ESR1=%08X ECR=%08X last=%08X rx=%u tx=%u timeout=%u err=%u busoff=%u drop=%u ovf=%u\r\n",
        channel, port->base->ESR1, port->base->ECR, stats->lastError,
        stats->rxFrames, stats->txFrames, stats->txTimeout, stats->errors,
        stats->busOff, stats->rxDropped, stats->rxOverflow);
}

/*
- function: APP_CAN_Clock
- brief Restore the selected channel's functional clock through the board clock helper.
- Used before initialization and after deinitialization; does not change the other channel.
- param channel : Physical CAN channel index, 0 or 1.
- return None.
*/
static void APP_CAN_Clock(uint8_t channel)
{
    BOARD_InitCANClock(channel);
}

/*
- function: APP_CAN_CalculateTiming
- brief Calculate nominal and data-phase timing with the application's sample-point policy.
- At 1M nominal sampling is 75%; other nominal rates retain the SDK calculation.
- Default data timing retains SDK values through 2M and targets 75% above 2M, quantized to Tq.
- param bitRate : Valid nominal bit rate in bit/s, at most 1000000.
- param bitRateFD : Valid data bit rate in bit/s, not below the nominal rate.
- param samplePoint : Data sample point in permille; 0 selects defaults; ignored for equal rates.
- param clock : Functional CAN clock in Hz; callers use the board's verified 80 MHz clock.
- param timing : Non-NULL caller-owned output timing structure, valid only after success.
- return true when supported timing is found; false when timing cannot be represented.
*/
__attribute__((noinline)) /* kept out of line so ELF-based tests can call it */
bool APP_CAN_CalculateTiming(
    uint32_t bitRate, uint32_t bitRateFD, uint32_t samplePoint, uint32_t clock, flexcan_timing_config_t *timing)
{
    if (!FLEXCAN_FDCalculateImprovedTimingValues(CAN0, bitRate, bitRateFD, clock, timing))
        return false;
    if (bitRate == 1000000U)
    {
        uint32_t nominalQuanta = timing->phaseSeg1 + timing->phaseSeg2 + timing->propSeg + 4U;
        uint32_t nominalPhaseSeg2 = (nominalQuanta + 2U) / 4U;
        timing->phaseSeg1 = nominalPhaseSeg2 - 1U;
        timing->phaseSeg2 = nominalPhaseSeg2 - 1U;
        timing->propSeg = nominalQuanta - 2U * nominalPhaseSeg2 - 2U;
        timing->rJumpwidth = nominalPhaseSeg2 - 1U;
    }
    if (bitRateFD == bitRate || (samplePoint == 0U && bitRateFD <= 2000000U))
        return true;
    if (samplePoint == 0U)
        samplePoint = 750U;
    uint32_t quanta = clock / bitRateFD;
    uint32_t phaseSeg2 = quanta - (quanta * samplePoint + 500U) / 1000U;
    uint32_t segment1 = quanta - 1U - phaseSeg2;
    if (samplePoint >= 1000U || phaseSeg2 < 2U || segment1 < 2U ||
        phaseSeg2 > (CAN_EDCBT_DTSEG2_MASK >> CAN_EDCBT_DTSEG2_SHIFT) + 1U ||
        segment1 > (CAN_EDCBT_DTSEG1_MASK >> CAN_EDCBT_DTSEG1_SHIFT) + 1U)
        return false;
    uint32_t phaseSeg1 = segment1 < phaseSeg2 ? segment1 : phaseSeg2;
    timing->fpreDivider = 0U;
    timing->fpropSeg = segment1 - phaseSeg1;
    timing->fphaseSeg1 = phaseSeg1 - 1U;
    timing->fphaseSeg2 = phaseSeg2 - 1U;
    timing->frJumpwidth = phaseSeg1 - 1U;
    return true;
}

/*
- function: APP_CAN_Arm
- brief Start a nonblocking receive into one persistent channel mailbox buffer.
- Called initially and after each receive callback to keep the mailbox armed.
- param port : Initialized CAN channel state with a valid driver handle.
- param slot : Receive-buffer slot, 0 for standard IDs or 1 for extended IDs.
- return None; the driver submission status is not propagated.
*/
static void APP_CAN_Arm(app_can_port_t *port, uint8_t slot)
{
    flexcan_mb_transfer_t transfer = {0};
    transfer.mbIdx = s_rxMailbox[slot];
    transfer.framefd = &port->receive[slot];
    (void)FLEXCAN_TransferFDReceiveNonBlocking(port->base, &port->handle, &transfer);
}

/*
- function: APP_CAN_Callback
- brief Handle driver completion and error events in CAN interrupt context.
- Copies valid received frames into the RX ring and rearms their mailbox without blocking.
- TX completion is deferred to the main-loop service through the txDone flag.
- param base : Controller instance supplied by the driver; unused directly.
- param handle : Transfer handle supplied by the driver; unused directly.
- param status : Driver event identifying TX, RX, overflow or error handling.
- param result : Mailbox index for transfers, or error flags for an error-status event.
- param userData : Persistent app_can_port_t state registered when creating the handle.
- return None.
*/
static FLEXCAN_CALLBACK(APP_CAN_Callback)
{
    app_can_port_t *port = (app_can_port_t *)userData;
    app_can_stats_t *stats = &g_canStats[port->channel];
    (void)base;
    (void)handle;
    if (status == kStatus_FLEXCAN_TxIdle && result == 1U)
    {
        port->txDone = true;
        return;
    }
    if (status == kStatus_FLEXCAN_ErrorStatus)
    {
        stats->lastError = (uint32_t)result;
        ++stats->errors;
        return;
    }
    if (status != kStatus_FLEXCAN_RxIdle && status != kStatus_FLEXCAN_RxOverflow)
        return;
    for (uint8_t slot = 0U; slot < 2U; ++slot)
    {
        if (result != s_rxMailbox[slot])
            continue;
        flexcan_fd_frame_t *source = &port->receive[slot];
        if (status == kStatus_FLEXCAN_RxOverflow)
            ++stats->rxOverflow;
        if (port->rxHead - port->rxTail < APP_CAN_RX_CAPACITY && source->length <= 15U &&
            (source->edl != 0U || source->length <= 8U) && source->type == kFLEXCAN_FrameTypeData)
        {
            app_can_frame_t *frame = &port->rxQueue[port->rxHead % APP_CAN_RX_CAPACITY];
            frame->extended = source->format == kFLEXCAN_FrameFormatExtend;
            frame->id = frame->extended ? source->id & 0x1FFFFFFFU : (source->id >> 18U) & 0x7FFU;
            frame->fd = source->edl != 0U;
            frame->dlc = (uint8_t)source->length;
            frame->len = APP_BRIDGE_DlcToLength(frame->dlc);
            for (uint8_t index = 0U; index < frame->len; ++index)
                frame->data[index] = ((uint8_t *)source->dataWord)[index ^ 3U];
            __DMB();
            ++port->rxHead;
            ++stats->rxFrames;
        }
        else
            ++stats->rxDropped;
        APP_CAN_Arm(port, slot);
    }
}

/*
- function: APP_CAN_Configure
- brief Validate and apply one channel's bit rates and outgoing frame mode.
- Call from the main loop; accepted reconfiguration reinitializes mailboxes and clears RX data.
- Pending TX prevents reconfiguration; the configuration is copied before returning successfully.
- param channel : Physical CAN channel index, 0 or 1.
- param config : Requested rates in bit/s, FD mode and optional data sample point in permille.
- return APP_RESULT_OK on success, BUSY while TX is pending, or INVALID for rejected settings.
*/
app_result_t APP_CAN_Configure(uint8_t channel, const app_can_config_t *config)
{
    if (channel >= APP_CAN_COUNT || config == NULL || config->bitRate == 0U ||
        config->bitRate > 1000000U || config->bitRateFD < config->bitRate ||
        config->bitRateFD > FLEXCAN_MAX_CANFD_BITRATE)
        return APP_RESULT_INVALID;
    app_can_port_t *port = &s_ports[channel];
    flexcan_config_t hardware;
    flexcan_timing_config_t timing = {0};
    uint32_t clock = BOARD_GetCANClockHz(channel);
    if (clock != BOARD_CAN_CLOCK_HZ || CLOCK_GetPLL1InClockRate() != BOARD_XTAL0_CLK_HZ ||
        clock % config->bitRate != 0U || clock % config->bitRateFD != 0U ||
        !APP_CAN_CalculateTiming(config->bitRate, config->bitRateFD, config->dataSamplePoint, clock, &timing))
        return APP_RESULT_INVALID;
    if (port->txActive || port->txHead != port->txTail)
        return APP_RESULT_BUSY;
    DisableIRQ(s_irqs[channel]);
    if (port->initialized)
    {
        for (uint8_t slot = 0U; slot < 2U; ++slot)
            FLEXCAN_TransferFDAbortReceive(port->base, &port->handle, s_rxMailbox[slot]);
        FLEXCAN_Deinit(port->base);
        APP_CAN_Clock(channel);
        if (BOARD_GetCANClockHz(channel) != clock)
        {
            port->initialized = false;
            return APP_RESULT_INVALID;
        }
    }
    FLEXCAN_GetDefaultConfig(&hardware);
    hardware.bitRate = config->bitRate;
    hardware.bitRateFD = config->bitRateFD;
    hardware.timingConfig = timing;
    hardware.maxMbNum = 3U;
    hardware.enableIndividMask = true;
    hardware.disableSelfReception = !APP_CAN_USE_LOOPBACK;
    hardware.enableLoopBack = APP_CAN_USE_LOOPBACK;
#if defined(FSL_FEATURE_FLEXCAN_HAS_ENDIANNESS_SELECTION) && FSL_FEATURE_FLEXCAN_HAS_ENDIANNESS_SELECTION
    hardware.payloadEndianness = kFLEXCAN_bigEndian;
#endif
    FLEXCAN_FDInit(port->base, &hardware, clock, kFLEXCAN_64BperMB, config->bitRateFD != config->bitRate);
    port->base->CTRL1 &= ~CAN_CTRL1_BOFFREC_MASK;
    FLEXCAN_TransferCreateHandle(port->base, &port->handle, APP_CAN_Callback, port);
    FLEXCAN_SetRxIndividualMask(port->base, 0U, FLEXCAN_RX_MB_STD_MASK(0U, 1U, 1U));
    FLEXCAN_SetRxIndividualMask(port->base, 2U, FLEXCAN_RX_MB_EXT_MASK(0U, 1U, 1U));
    flexcan_rx_mb_config_t receive = {0};
    receive.type = kFLEXCAN_FrameTypeData;
    receive.format = kFLEXCAN_FrameFormatStandard;
    FLEXCAN_SetFDRxMbConfig(port->base, 0U, &receive, true);
    receive.format = kFLEXCAN_FrameFormatExtend;
    FLEXCAN_SetFDRxMbConfig(port->base, 2U, &receive, true);
    FLEXCAN_SetFDTxMbConfig(port->base, 1U, true);
    port->rxHead = 0U;
    port->rxTail = 0U;
    port->config = *config;
    port->wasBusOff = false;
    port->initialized = true;
    for (uint8_t slot = 0U; slot < 2U; ++slot)
        APP_CAN_Arm(port, slot);
    FLEXCAN_EnableInterrupts(port->base, kFLEXCAN_ErrorInterruptEnable | kFLEXCAN_BusOffInterruptEnable);
    NVIC_ClearPendingIRQ(s_irqs[channel]);
    NVIC_SetPriority(s_irqs[channel], 2U);
    EnableIRQ(s_irqs[channel]);
    APP_CAN_Report(channel, "configured");
    return APP_RESULT_OK;
}

/*
- function: APP_CAN_Init
- brief Initialize both CAN channels, queues and interrupt-driven receive mailboxes.
- Call once after board hardware setup; defaults are 500k nominal, 2M data and Classic TX.
- param None.
- return true if both channels initialize successfully; false if either configuration fails.
*/
bool APP_CAN_Init(void)
{
    memset(s_ports, 0, sizeof(s_ports));
    app_can_config_t config = {500000U, 2000000U, false, false};
    for (uint8_t channel = 0U; channel < APP_CAN_COUNT; ++channel)
    {
        s_ports[channel].base = channel == 0U ? CAN0 : CAN1;
        s_ports[channel].channel = channel;
        APP_CAN_Clock(channel);
        if (APP_CAN_Configure(channel, &config) != APP_RESULT_OK)
            return false;
    }
    return true;
}

/*
- function: APP_CAN_Send
- brief Copy a frame into one channel's bounded transmit queue.
- Call from the main loop and continue calling APP_CAN_Service to advance transmission.
- Success means queued, not physically delivered; outgoing FD/BRS uses the channel configuration.
- param channel : Physical CAN channel index, 0 or 1.
- param frame : Borrowed input frame with valid ID, DLC and payload length; reusable after the call.
- return APP_RESULT_OK if queued, BUSY if the queue is full, or INVALID for rejected input/state.
*/
app_result_t APP_CAN_Send(uint8_t channel, const app_can_frame_t *frame)
{
    if (channel >= APP_CAN_COUNT || frame == NULL || frame->dlc > 15U ||
        frame->len != APP_BRIDGE_DlcToLength(frame->dlc) ||
        frame->id > (frame->extended ? 0x1FFFFFFFU : 0x7FFU))
        return APP_RESULT_INVALID;
    app_can_port_t *port = &s_ports[channel];
    if (!port->initialized || (!port->config.fdEnable && frame->dlc > 8U))
        return APP_RESULT_INVALID;
    if (port->txHead - port->txTail == APP_CAN_TX_CAPACITY)
        return APP_RESULT_BUSY;
    port->txQueue[port->txHead % APP_CAN_TX_CAPACITY] = *frame;
    ++port->txHead;
    return APP_RESULT_OK;
}

/*
- function: APP_CAN_Poll
- brief Copy and remove the oldest received frame from one channel's RX ring.
- Use one main-loop consumer; no frame is removed and the output is unchanged when empty.
- param channel : Initialized physical channel index, 0 or 1; caller must validate it.
- param frame : Non-NULL caller-owned output frame buffer.
- return true if a frame was copied; false if the RX ring is empty.
*/
bool APP_CAN_Poll(uint8_t channel, app_can_frame_t *frame)
{
    app_can_port_t *port = &s_ports[channel];
    if (port->rxTail == port->rxHead)
        return false;
    __DMB();
    *frame = port->rxQueue[port->rxTail % APP_CAN_RX_CAPACITY];
    __DMB();
    ++port->rxTail;
    return true;
}

/*
- function: APP_CAN_ResetSession
- brief Abort active TX and discard queued TX and unread RX frames for one channel.
- Used on CDC session cleanup; preserves CAN configuration and diagnostic counters.
- param channel : Initialized physical channel index, 0 or 1; caller must validate it.
- return None.
*/
void APP_CAN_ResetSession(uint8_t channel)
{
    app_can_port_t *port = &s_ports[channel];
    uint32_t interrupt = DisableGlobalIRQ();
    if (port->txActive)
        FLEXCAN_TransferFDAbortSend(port->base, &port->handle, 1U);
    port->txActive = false;
    port->txDone = false;
    port->txHead = 0U;
    port->txTail = 0U;
    port->rxTail = port->rxHead;
    EnableGlobalIRQ(interrupt);
}

/*
- function: APP_CAN_CheckIdleClock
- brief Compare idle CAN TIMER increments with the main-loop millisecond timebase.
- Reports up to six 5-second windows and stops permanently after traffic or errors are observed.
- Uses short TIMER intervals to avoid ambiguous wrap counts; estimates are not scope measurements.
- param channel : Initialized physical CAN channel index, 0 or 1.
- param milliseconds : Current wrapping 32-bit millisecond counter.
- return None.
*/
static void APP_CAN_CheckIdleClock(uint8_t channel, uint32_t milliseconds)
{
    typedef struct
    {
        uint32_t sampleAt;
        uint32_t ticks;
        uint32_t elapsed;
        uint32_t nextReport;
        uint16_t timer;
        uint8_t reports;
        bool done;
    } clock_probe_t;
    static clock_probe_t probes[APP_CAN_COUNT];
    clock_probe_t *probe = &probes[channel];
    app_can_port_t *port = &s_ports[channel];
    app_can_stats_t *stats = &g_canStats[channel];
    if (probe->done)
        return;
    if (stats->rxFrames != 0U || stats->txFrames != 0U || stats->errors != 0U ||
        port->txActive || port->txHead != port->txTail)
    {
        probe->done = true;
        PRINTF("CAN%u idle-clock: stopped because bus activity or errors were detected\r\n", channel);
        return;
    }
    uint32_t elapsed = milliseconds - probe->sampleAt;
    if (probe->sampleAt != 0U && elapsed < 10U)
        return;
    uint16_t timer = (uint16_t)port->base->TIMER;
    if (probe->sampleAt == 0U)
        probe->nextReport = milliseconds + 5000U;
    /* TIMER is 16-bit, so only short intervals are unambiguous. */
    else if (elapsed <= 20U)
    {
        probe->ticks += (uint16_t)(timer - probe->timer);
        probe->elapsed += elapsed;
    }
    probe->sampleAt = milliseconds;
    probe->timer = timer;
    if ((int32_t)(milliseconds - probe->nextReport) >= 0 && probe->elapsed != 0U)
    {
        uint32_t nominalEstimate = (uint32_t)((uint64_t)probe->ticks * 1000U / probe->elapsed);
        uint32_t quanta = 3U + ((port->base->ENCBT & CAN_ENCBT_NTSEG1_MASK) >> CAN_ENCBT_NTSEG1_SHIFT) +
                          ((port->base->ENCBT & CAN_ENCBT_NTSEG2_MASK) >> CAN_ENCBT_NTSEG2_SHIFT);
        uint32_t divider = 1U + ((port->base->EPRS & CAN_EPRS_ENPRESDIV_MASK) >> CAN_EPRS_ENPRESDIV_SHIFT);
        probe->nextReport += 5000U;
        probe->done = ++probe->reports >= 6U;
        PRINTF("CAN%u idle-clock: systick_ms=%u valid_ms=%u ticks=%u nominal_est=%u nominal_cfg=%u pe_est=%u board=%u\r\n",
               channel, milliseconds, probe->elapsed, probe->ticks, nominalEstimate, port->config.bitRate,
               nominalEstimate * quanta * divider, BOARD_GetCANClockHz(channel));
    }
}

/*
- function: APP_CAN_Service
- brief Advance queued transmission, handle completion/timeouts and report channel activity.
- Call frequently for both channels from the main loop; bus-off or 1-second TX timeout aborts TX.
- Starts the next frame when idle; unsuccessful driver submission leaves that frame queued for retry.
- param channel : Initialized physical CAN channel index, 0 or 1.
- param milliseconds : Current wrapping 32-bit millisecond counter used for elapsed-time checks.
- return None.
*/
void APP_CAN_Service(uint8_t channel, uint32_t milliseconds)
{
    static uint32_t lastReport[APP_CAN_COUNT];
    static uint32_t lastActivity[APP_CAN_COUNT];
    app_can_port_t *port = &s_ports[channel];
    app_can_stats_t *stats = &g_canStats[channel];
    APP_CAN_CheckIdleClock(channel, milliseconds);
    if (milliseconds - lastReport[channel] >= 1000U)
    {
        uint32_t activity = stats->rxFrames + stats->txFrames + stats->errors + stats->txTimeout + stats->busOff;
        lastReport[channel] = milliseconds;
        if (activity != lastActivity[channel])
        {
            lastActivity[channel] = activity;
            APP_CAN_Report(channel, "activity");
        }
    }
    bool busOff = (port->base->ESR1 & CAN_ESR1_FLTCONF(2U)) != 0U;
    if (busOff && !port->wasBusOff)
        ++g_canStats[channel].busOff;
    port->wasBusOff = busOff;
    if (port->txActive)
    {
        if (port->txDone)
        {
            port->txActive = false;
            ++port->txTail;
            ++g_canStats[channel].txFrames;
        }
        else if (busOff || milliseconds - port->txStarted >= APP_CAN_TX_TIMEOUT_MS)
        {
            uint32_t interrupt = DisableGlobalIRQ();
            FLEXCAN_TransferFDAbortSend(port->base, &port->handle, 1U);
            port->txActive = false;
            ++port->txTail;
            ++g_canStats[channel].txTimeout;
            EnableGlobalIRQ(interrupt);
        }
    }
    if (busOff || port->txActive || port->txHead == port->txTail)
        return;
    const app_can_frame_t *source = &port->txQueue[port->txTail % APP_CAN_TX_CAPACITY];
    memset(&port->transmit, 0, sizeof(port->transmit));
    port->transmit.id = source->extended ? FLEXCAN_ID_EXT(source->id) : FLEXCAN_ID_STD(source->id);
    port->transmit.format = source->extended ? kFLEXCAN_FrameFormatExtend : kFLEXCAN_FrameFormatStandard;
    port->transmit.type = kFLEXCAN_FrameTypeData;
    port->transmit.length = source->dlc;
    port->transmit.edl = port->config.fdEnable;
    port->transmit.brs = port->config.fdEnable && port->config.bitRateFD != port->config.bitRate;
    for (uint8_t index = 0U; index < source->len; ++index)
        ((uint8_t *)port->transmit.dataWord)[index ^ 3U] = source->data[index];
    flexcan_mb_transfer_t transfer = {0};
    transfer.mbIdx = 1U;
    transfer.framefd = &port->transmit;
    uint32_t interrupt = DisableGlobalIRQ();
    port->txDone = false;
    if (FLEXCAN_TransferFDSendNonBlocking(port->base, &port->handle, &transfer) == kStatus_Success)
    {
        port->txActive = true;
        port->txStarted = milliseconds;
    }
    EnableGlobalIRQ(interrupt);
}