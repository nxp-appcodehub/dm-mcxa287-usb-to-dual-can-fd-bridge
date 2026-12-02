/*
 * Copyright 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "app_usb.h"
#include "app_can.h"
#include "board.h"
#include "clock_config.h"
#include "usb_device_config.h"
#include "usb.h"
#include "usb_device.h"
#include "usb_device_class.h"
#include "usb_device_cdc_acm.h"
#include "usb_device_ch9.h"
#include "usb_device_descriptor.h"
#include "usb_phy.h"
#include <string.h>

#define APP_USB_CONTROLLER kUSB_ControllerEhci0
#define APP_USB_QUEUE_CAPACITY 4096U
#define APP_USB_PACKET_SIZE 512U

typedef struct
{
    class_handle_t handle;
    bool configured;
    bool open;
    bool resetPending;
    bool rxArmed;
    bool rxReady;
    bool txBusy;
    bool needsZlp;
    bool notificationBusy;
    uint16_t rxLength;
    uint16_t rxOffset;
    uint32_t txHead;
    uint32_t txTail;
    uint8_t queue[APP_USB_QUEUE_CAPACITY];
    app_bridge_port_t bridge;
} app_usb_port_t;

static app_usb_port_t s_ports[2];
static usb_device_handle s_device;
static uint8_t s_speed = USB_SPEED_FULL;
static uint8_t s_configuration;
static uint16_t s_packetSize = 64U;
static const uint8_t s_bulkEndpoint[2] = {USB_CDC_VCOM_DIC_BULK_IN_ENDPOINT,
                                       USB_CDC_VCOM_DIC_BULK_IN_ENDPOINT_2};
static const uint8_t s_notifyEndpoint[2] = {USB_CDC_VCOM_CIC_INTERRUPT_IN_ENDPOINT,
                                         USB_CDC_VCOM_CIC_INTERRUPT_IN_ENDPOINT_2};
static const app_bridge_ops_t s_bridgeOps = {APP_CAN_Configure, APP_CAN_Send};
app_usb_stats_t g_usbStats[2];

USB_DMA_NONINIT_DATA_ALIGN(USB_DATA_ALIGN_SIZE) static uint8_t s_receive[2][APP_USB_PACKET_SIZE];
USB_DMA_NONINIT_DATA_ALIGN(USB_DATA_ALIGN_SIZE) static uint8_t s_transmit[2][APP_USB_PACKET_SIZE];
USB_DMA_INIT_DATA_ALIGN(USB_DATA_ALIGN_SIZE) static uint8_t s_lineCoding[2][8] = {
    {0x00, 0xC2, 0x01, 0x00, 0, 0, 8, 0}, {0x00, 0xC2, 0x01, 0x00, 0, 0, 8, 0}};
USB_DMA_INIT_DATA_ALIGN(USB_DATA_ALIGN_SIZE) static uint8_t s_notification[2][16];
USB_DMA_INIT_DATA_ALIGN(USB_DATA_ALIGN_SIZE) static uint8_t s_features[2][8];

/*
- function: APP_USB_ResetPort
- brief Close one CDC session and mark its bridge queues for deferred cleanup.
- Clears transfer state here; APP_USB_Service later flushes protocol, USB and CAN queues.
- param channel : CDC/CAN channel index, 0 or 1.
- param cancel : true to cancel bulk endpoint transfers if the port is configured.
- return None.
*/
static void APP_USB_ResetPort(uint8_t channel, bool cancel)
{
    app_usb_port_t *port = &s_ports[channel];
    port->open = false;
    if (cancel && port->configured)
    {
        (void)USB_DeviceCancel(s_device, s_bulkEndpoint[channel] | 0x80U);
        (void)USB_DeviceCancel(s_device, s_bulkEndpoint[channel]);
    }
    port->rxArmed = false;
    port->rxReady = false;
    port->rxOffset = 0U;
    port->rxLength = 0U;
    port->txBusy = false;
    port->needsZlp = false;
    port->resetPending = true;
}

/*
- function: APP_USB_ClassCallback
- brief Handle CDC transfer completions and class-specific control requests.
- Invoked by the USB stack; DTR controls session opening and deferred cleanup on close.
- Line coding and feature buffers are persistent per-port storage, not caller-owned allocations.
- param handle : CDC class handle identifying one of the two registered ports.
- param event : CDC event selecting transfer, notification or control-request handling.
- param parameter : SDK event-specific transfer message or CDC request structure when needed.
- return kStatus_USB_Success for handled events, InvalidHandle for an unknown port,
- or kStatus_USB_InvalidRequest for an unsupported request or feature selector.
*/
static usb_status_t APP_USB_ClassCallback(class_handle_t handle, uint32_t event, void *parameter)
{
    uint8_t channel;
    for (channel = 0U; channel < 2U; ++channel)
        if (s_ports[channel].handle == handle)
            break;
    if (channel == 2U)
        return kStatus_USB_InvalidHandle;
    app_usb_port_t *port = &s_ports[channel];
    usb_device_endpoint_callback_message_struct_t *message = parameter;
    usb_device_cdc_acm_request_param_struct_t *request = parameter;
    switch (event)
    {
        case kUSB_DeviceCdcEventRecvResponse:
            port->rxArmed = false;
            if (message->length <= s_packetSize && port->configured)
            {
                port->rxLength = (uint16_t)message->length;
                port->rxOffset = 0U;
                port->rxReady = message->length != 0U;
            }
            return kStatus_USB_Success;
        case kUSB_DeviceCdcEventSendResponse:
            port->txBusy = false;
            port->needsZlp = message->length != 0U && message->length <= APP_USB_PACKET_SIZE &&
                             message->length % s_packetSize == 0U && port->configured && port->open;
            return kStatus_USB_Success;
        case kUSB_DeviceCdcEventSerialStateNotif:
            port->notificationBusy = false;
            ((usb_device_cdc_acm_struct_t *)handle)->hasSentState = 0U;
            return kStatus_USB_Success;
        case kUSB_DeviceCdcEventGetLineCoding:
            *request->buffer = s_lineCoding[channel];
            *request->length = 7U;
            return kStatus_USB_Success;
        case kUSB_DeviceCdcEventSetLineCoding:
            if (request->isSetup)
            {
                *request->buffer = s_lineCoding[channel];
                *request->length = 7U;
            }
            return kStatus_USB_Success;
        case kUSB_DeviceCdcEventGetCommFeature:
        case kUSB_DeviceCdcEventSetCommFeature:
        case kUSB_DeviceCdcEventClearCommFeature:
        {
            uint8_t offset;
            if (request->setupValue == USB_DEVICE_CDC_FEATURE_ABSTRACT_STATE)
                offset = 0U;
            else if (request->setupValue == USB_DEVICE_CDC_FEATURE_COUNTRY_SETTING)
                offset = 4U;
            else
                return kStatus_USB_InvalidRequest;
            if (event == kUSB_DeviceCdcEventClearCommFeature)
                memset(&s_features[channel][offset], 0, 2U);
            else if (event == kUSB_DeviceCdcEventGetCommFeature || request->isSetup)
            {
                *request->buffer = &s_features[channel][offset];
                *request->length = 2U;
            }
            return kStatus_USB_Success;
        }
        case kUSB_DeviceCdcEventSetControlLineState:
        {
            bool open = (request->setupValue & USB_DEVICE_CDC_CONTROL_SIG_BITMAP_DTE_PRESENCE) != 0U;
            if (!open && port->open)
                APP_USB_ResetPort(channel, true);
            port->open = open;
            if (!port->notificationBusy)
            {
                uint8_t *notification = s_notification[channel];
                memset(notification, 0, 16U);
                notification[0] = 0xA1U;
                notification[1] = USB_DEVICE_CDC_NOTIF_SERIAL_STATE;
                notification[4] = channel * 2U;
                notification[6] = 2U;
                notification[8] = open ? 3U : 0U;
                port->notificationBusy = true;
                if (USB_DeviceCdcAcmSend(handle, s_notifyEndpoint[channel], notification, 10U) != kStatus_USB_Success)
                    port->notificationBusy = false;
            }
            return kStatus_USB_Success;
        }
        case kUSB_DeviceCdcEventSendBreak:
            return kStatus_USB_Success;
        default:
            return kStatus_USB_InvalidRequest;
    }
}

extern usb_device_class_struct_t g_UsbDeviceCdcVcomConfig[2];
static usb_device_class_config_struct_t s_classes[2] = {
    {APP_USB_ClassCallback, NULL, &g_UsbDeviceCdcVcomConfig[0]},
    {APP_USB_ClassCallback, NULL, &g_UsbDeviceCdcVcomConfig[1]}};

/*
- function: APP_USB_DeviceCallback
- brief Handle composite-device lifecycle events and standard descriptor requests.
- Reset, detach and configuration changes close both sessions and schedule queue cleanup.
- A bus reset also updates descriptor sizes and bulk packet size for the negotiated speed.
- param handle : USB device handle supplied by the stack.
- param event : Device event identifying the request or lifecycle transition.
- param parameter : Event-specific configuration/interface value or descriptor request structure.
- return kStatus_USB_Success for accepted events, InvalidRequest for unsupported requests,
- or the status returned by the selected descriptor helper.
*/
static usb_status_t APP_USB_DeviceCallback(usb_device_handle handle, uint32_t event, void *parameter)
{
    switch (event)
    {
        case kUSB_DeviceEventBusReset:
            s_configuration = 0U;
            for (uint8_t channel = 0U; channel < 2U; ++channel)
            {
                APP_USB_ResetPort(channel, false);
                s_ports[channel].configured = false;
                s_ports[channel].notificationBusy = false;
            }
            if (USB_DeviceClassGetSpeed(APP_USB_CONTROLLER, &s_speed) == kStatus_USB_Success)
            {
                USB_DeviceSetSpeed(handle, s_speed);
                s_packetSize = s_speed == USB_SPEED_HIGH ? 512U : 64U;
            }
            return kStatus_USB_Success;
        case kUSB_DeviceEventDetach:
            s_configuration = 0U;
            for (uint8_t channel = 0U; channel < 2U; ++channel)
            {
                APP_USB_ResetPort(channel, true);
                s_ports[channel].configured = false;
                s_ports[channel].notificationBusy = false;
            }
            return kStatus_USB_Success;
        case kUSB_DeviceEventSetConfiguration:
        {
            uint8_t configuration = *(uint8_t *)parameter;
            if (configuration > USB_COMPOSITE_CONFIGURE_INDEX)
                return kStatus_USB_InvalidRequest;
            s_configuration = configuration;
            for (uint8_t channel = 0U; channel < 2U; ++channel)
            {
                APP_USB_ResetPort(channel, false);
                s_ports[channel].configured = configuration != 0U;
                s_ports[channel].notificationBusy = false;
            }
            return kStatus_USB_Success;
        }
        case kUSB_DeviceEventGetConfiguration:
            *(uint8_t *)parameter = s_configuration;
            return kStatus_USB_Success;
        case kUSB_DeviceEventSetInterface:
        {
            uint16_t interface = *(uint16_t *)parameter;
            return s_configuration != 0U && (interface >> 8U) < USB_INTERFACE_COUNT &&
                           (interface & 0xFFU) == 0U ? kStatus_USB_Success : kStatus_USB_InvalidRequest;
        }
        case kUSB_DeviceEventGetInterface:
            if ((*(uint16_t *)parameter >> 8U) >= USB_INTERFACE_COUNT)
                return kStatus_USB_InvalidRequest;
            *(uint16_t *)parameter &= 0xFF00U;
            return kStatus_USB_Success;
        case kUSB_DeviceEventGetDeviceDescriptor:
            return USB_DeviceGetDeviceDescriptor(handle, parameter);
        case kUSB_DeviceEventGetConfigurationDescriptor:
            return USB_DeviceGetConfigurationDescriptor(handle, parameter);
        case kUSB_DeviceEventGetStringDescriptor:
            return USB_DeviceGetStringDescriptor(handle, parameter);
        default:
            return kStatus_USB_InvalidRequest;
    }
}

static usb_device_class_config_list_struct_t s_classList = {s_classes, APP_USB_DeviceCallback, 2U};

/*
- function: APP_USB_ClockInit
- brief Prepare USB power, crystal-derived clocks and the high-speed PHY.
- Requires board hardware setup and the board crystal; modifies power and clock registers.
- param None.
- return true after PHY initialization succeeds; false on checked power/crystal timeouts or PHY failure.
*/
static bool APP_USB_ClockInit(void)
{
    usb_phy_config_struct_t phy = {BOARD_USB_PHY_D_CAL, BOARD_USB_PHY_TXCAL45DP, BOARD_USB_PHY_TXCAL45DM};
    uint32_t timeout = 1000000U;
    SPC0->ACTIVE_VDELAY = 0x0500U;
    SPC0->ACTIVE_CFG = (SPC0->ACTIVE_CFG & ~SPC_ACTIVE_CFG_CORELDO_VDD_DS_MASK) | SPC_ACTIVE_CFG_CORELDO_VDD_LVL(3U);
    while ((SPC0->SC & SPC_SC_BUSY_MASK) != 0U)
        if (--timeout == 0U)
            return false;
    if ((SCG0->LDOCSR & SCG_LDOCSR_LDOEN_MASK) == 0U)
    {
        SCG0->TRIM_LOCK = 0x5A5A0001U;
        SCG0->LDOCSR |= SCG_LDOCSR_LDOEN_MASK;
        timeout = 1000000U;
        while ((SCG0->LDOCSR & SCG_LDOCSR_VOUT_OK_MASK) == 0U)
            if (--timeout == 0U)
                return false;
    }
    MRCC0->MRCC_GLB_CC2_SET = MRCC_MRCC_GLB_CC2_USB1_MASK | MRCC_MRCC_GLB_CC2_USB1_PHY_MASK;
    SCG0->SOSCCFG = (SCG0->SOSCCFG & ~(SCG_SOSCCFG_RANGE_MASK | SCG_SOSCCFG_EREFS_MASK)) |
                    (1U << SCG_SOSCCFG_RANGE_SHIFT) | SCG_SOSCCFG_EREFS_MASK;
    SCG0->SOSCCSR |= SCG_SOSCCSR_SOSCEN_MASK;
    timeout = 1000000U;
    while ((SCG0->SOSCCSR & SCG_SOSCCSR_SOSCVLD_MASK) == 0U)
        if (--timeout == 0U)
            return false;
    CLOCK_AttachClk(kPHY_CLK_XTAL_to_USBHS);
    CLOCK_AttachClk(kCLK_IN_to_USBHS_PHY);
    CLOCK_EnableClock(kCLOCK_GateUSBHS);
    CLOCK_EnableClock(kCLOCK_GateUSBHS_PHY);
    CLOCK_SetClockDiv(kCLOCK_DivUSBHS_PHY, 1U);
    CLOCK_EnableUsbhsPhyPllClock(BOARD_XTAL0_CLK_HZ);
    CLOCK_EnableUsbhsClock();
    return USB_EhciPhyInit(APP_USB_CONTROLLER, BOARD_XTAL0_CLK_HZ, &phy) == kStatus_USB_Success;
}

/*
- function: APP_USB_Init
- brief Initialize two CDC bridge ports and start the EHCI USB device.
- Call once after board and CAN initialization; enables USB1_HS interrupts before starting the device.
- Both ports still require host configuration and DTR before protocol traffic is processed.
- param None.
- return true if clocks, class initialization and device start succeed; false otherwise.
*/
bool APP_USB_Init(void)
{
    for (uint8_t channel = 0U; channel < 2U; ++channel)
        APP_BRIDGE_Init(&s_ports[channel].bridge, channel, &s_bridgeOps);
    if (!APP_USB_ClockInit() || USB_DeviceClassInit(APP_USB_CONTROLLER, &s_classList, &s_device) != kStatus_USB_Success)
        return false;
    for (uint8_t channel = 0U; channel < 2U; ++channel)
        s_ports[channel].handle = s_classes[channel].classHandle;
    NVIC_SetPriority(USB1_HS_IRQn, 3U);
    EnableIRQ(USB1_HS_IRQn);
    SDK_DelayAtLeastUs(5000U, SDK_DEVICE_MAXIMUM_CPU_CLOCK_FREQUENCY);
    return USB_DeviceRun(s_device) == kStatus_USB_Success;
}

/*
- function: USB1_HS_IRQHandler
- brief Dispatch the USB1 high-speed interrupt to the EHCI device driver.
- Entered through the interrupt vector after APP_USB_Init; not an application polling API.
- param None.
- return None.
*/
void USB1_HS_IRQHandler(void)
{
    USB_DeviceEhciIsrFunction(s_device);
    SDK_ISR_EXIT_BARRIER;
}

/*
- function: APP_USB_Service
- brief Advance one CDC port's protocol parsing, identity replies and CAN report transfers.
- Call frequently for both channels from the main loop, including while ports are closed.
- Handles deferred session cleanup and retains unconsumed USB bytes while CAN is Busy.
- Polls up to eight CAN frames per call; closed ports discard reports and full queues count drops.
- Output uses per-channel queues and sends a zero-length packet when required by USB bulk framing.
- param channel : Initialized CDC/CAN channel index, 0 or 1.
- return None.
*/
void APP_USB_Service(uint8_t channel)
{
    app_usb_port_t *port = &s_ports[channel];
    DisableIRQ(USB1_HS_IRQn);
    if (port->resetPending)
    {
        APP_BRIDGE_Reset(&port->bridge);
        port->bridge.identifyRequested = false;
        APP_CAN_ResetSession(channel);
        port->txHead = 0U;
        port->txTail = 0U;
        port->resetPending = false;
        ++g_usbStats[channel].sessions;
    }
    if (port->configured)
    {
        if (port->open)
        {
            (void)APP_BRIDGE_Service(&port->bridge);
            if (port->rxReady)
            {
                port->rxOffset += (uint16_t)APP_BRIDGE_FeedFromUsb(
                    &port->bridge, &s_receive[channel][port->rxOffset], port->rxLength - port->rxOffset);
                if (port->rxOffset == port->rxLength)
                    port->rxReady = false;
            }
        }
        if (!port->rxArmed && !port->rxReady && !port->bridge.pending)
        {
            port->rxArmed = true;
            if (USB_DeviceCdcAcmRecv(port->handle, s_bulkEndpoint[channel], s_receive[channel], s_packetSize) !=
                kStatus_USB_Success)
            {
                port->rxArmed = false;
                ++g_usbStats[channel].usbErrors;
            }
        }
    }
    if (port->configured && port->open && port->bridge.identifyRequested)
    {
        uint8_t report[APP_BRIDGE_REPORT_MAX];
        size_t length = APP_BRIDGE_FormatIdentity(channel, report);
        if (length <= APP_USB_QUEUE_CAPACITY - (port->txHead - port->txTail))
        {
            for (size_t offset = 0U; offset < length; ++offset)
                port->queue[(port->txHead + offset) % APP_USB_QUEUE_CAPACITY] = report[offset];
            port->txHead += length;
            port->bridge.identifyRequested = false;
        }
    }
    for (uint8_t budget = 0U; budget < 8U; ++budget)
    {
        app_can_frame_t frame;
        uint8_t report[APP_BRIDGE_REPORT_MAX];
        if (!APP_CAN_Poll(channel, &frame))
            break;
        if (!port->configured || !port->open)
            continue;
        size_t length = APP_BRIDGE_Format(&frame, report);
        if (length == 0U || length > APP_USB_QUEUE_CAPACITY - (port->txHead - port->txTail))
        {
            ++g_usbStats[channel].dropped;
            continue;
        }
        for (size_t offset = 0U; offset < length; ++offset)
            port->queue[(port->txHead + offset) % APP_USB_QUEUE_CAPACITY] = report[offset];
        port->txHead += length;
        ++g_usbStats[channel].reports;
    }
    if (port->configured && port->open && !port->txBusy)
    {
        uint32_t length = port->needsZlp ? 0U : port->txHead - port->txTail;
        if (length > s_packetSize)
            length = s_packetSize;
        if (port->needsZlp || length != 0U)
        {
            for (uint32_t offset = 0U; offset < length; ++offset)
                s_transmit[channel][offset] = port->queue[(port->txTail + offset) % APP_USB_QUEUE_CAPACITY];
            port->txBusy = true;
            if (USB_DeviceCdcAcmSend(port->handle, s_bulkEndpoint[channel], length ? s_transmit[channel] : NULL,
                                     length) == kStatus_USB_Success)
                port->txTail += length;
            else
            {
                port->txBusy = false;
                ++g_usbStats[channel].usbErrors;
            }
        }
    }
    EnableIRQ(USB1_HS_IRQn);
}