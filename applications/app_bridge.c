/*
 * Copyright 2026 NXP
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "app_bridge.h"
#include <string.h>

static const char s_hex[] = "0123456789ABCDEF";
static const char s_configPrefix[] = "MCXCAN";

/*
- function: APP_BRIDGE_DlcToLength
- brief Convert a CAN data length code to its payload length.
- DLC values above 8 use the CAN FD payload-length mapping.
- param dlc : Data length code from 0 to 15.
- return Payload length in bytes, or 0 for an invalid DLC; DLC 0 also returns 0.
*/
uint8_t APP_BRIDGE_DlcToLength(uint8_t dlc)
{
    static const uint8_t lengths[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 20, 24, 32, 48, 64};
    return dlc < 16U ? lengths[dlc] : 0U;
}

/*
- function: APP_BRIDGE_Hex
- brief Decode one hexadecimal character.
- Uppercase and lowercase hexadecimal digits are accepted.
- param character : ASCII character to decode.
- return Integer from 0 to 15, or -1 if the character is not hexadecimal.
*/
static int APP_BRIDGE_Hex(char character)
{
    if (character >= '0' && character <= '9')
        return character - '0';
    if (character >= 'A' && character <= 'F')
        return character - 'A' + 10;
    if (character >= 'a' && character <= 'f')
        return character - 'a' + 10;
    return -1;
}

/*
- function: APP_BRIDGE_Decimal
- brief Parse a positive decimal integer from a bounded command buffer.
- Parsing stops before the first nondecimal character; no terminating NUL is required.
- param line : Input command bytes.
- param length : Number of valid bytes in line.
- param position : Input starting offset; updated as digits are consumed.
- param value : Output integer; may contain a partial value on failure.
- return true for a nonzero integer; false for missing digits, zero or overflow.
*/
static bool APP_BRIDGE_Decimal(const char *line, size_t length, size_t *position, uint32_t *value)
{
    size_t start = *position;
    *value = 0U;
    while (*position < length && line[*position] >= '0' && line[*position] <= '9')
    {
        uint32_t digit = (uint32_t)(line[*position] - '0');
        if (*value > (UINT32_MAX - digit) / 10U)
            return false;
        *value = *value * 10U + digit;
        ++*position;
    }
    return *position != start && *value != 0U;
}

/*
- function: APP_BRIDGE_Configure
- brief Decode a complete configuration command and invoke the channel callback.
- Supports SD/FD, decimal bit rates and optional P sample-point permille before N/E.
- The callback must consume or copy the temporary configuration before returning.
- param port : Initialized bridge state containing the complete command.
- return APP_RESULT_INVALID for malformed input; otherwise the configure callback result.
*/
static app_result_t APP_BRIDGE_Configure(app_bridge_port_t *port)
{
    app_can_config_t config = {0};
    size_t position = sizeof(s_configPrefix) - 1U;
    if (port->length <= position || memcmp(port->line, s_configPrefix, position) != 0)
        return APP_RESULT_INVALID;
    if (!APP_BRIDGE_Decimal(port->line, port->length, &position, &config.bitRate) ||
        position + 2U >= port->length)
        return APP_RESULT_INVALID;
    if (port->line[position] == 'F' && port->line[position + 1U] == 'D')
        config.fdEnable = true;
    else if (port->line[position] != 'S' || port->line[position + 1U] != 'D')
        return APP_RESULT_INVALID;
    position += 2U;
    if (!APP_BRIDGE_Decimal(port->line, port->length, &position, &config.bitRateFD))
        return APP_RESULT_INVALID;
    if (position < port->length && port->line[position] == 'P')
    {
        uint32_t samplePoint;
        ++position;
        if (!APP_BRIDGE_Decimal(port->line, port->length, &position, &samplePoint) || samplePoint >= 1000U)
            return APP_RESULT_INVALID;
        config.dataSamplePoint = (uint16_t)samplePoint;
    }
    if (position + 1U != port->length ||
        (port->line[position] != 'N' && port->line[position] != 'E'))
        return APP_RESULT_INVALID;
    config.txExtended = port->line[position] == 'E';
    if (config.bitRateFD < config.bitRate)
        config.bitRateFD = config.bitRate;
    return port->ops->configure(port->channel, &config);
}

/*
- function: APP_BRIDGE_Transmit
- brief Decode a standard or extended frame command and invoke the send callback.
- The DLC must match the payload length; the callback must copy any retained frame data.
- param port : Initialized bridge state containing a complete s/e frame command.
- return APP_RESULT_INVALID for malformed input; otherwise the send callback result.
*/
static app_result_t APP_BRIDGE_Transmit(app_bridge_port_t *port)
{
    app_can_frame_t frame = {0};
    frame.extended = port->line[0] == 'e' || port->line[0] == 'E';
    size_t idLength = frame.extended ? 8U : 3U;
    if (port->length < 2U + idLength)
        return APP_RESULT_INVALID;
    for (size_t position = 1U; position <= idLength; ++position)
    {
        int digit = APP_BRIDGE_Hex(port->line[position]);
        if (digit < 0)
            return APP_RESULT_INVALID;
        frame.id = (frame.id << 4U) | (uint32_t)digit;
    }
    int dlc = APP_BRIDGE_Hex(port->line[1U + idLength]);
    if (dlc < 0 || frame.id > (frame.extended ? 0x1FFFFFFFU : 0x7FFU))
        return APP_RESULT_INVALID;
    frame.dlc = (uint8_t)dlc;
    frame.len = APP_BRIDGE_DlcToLength(frame.dlc);
    if (port->length != 2U + idLength + 2U * frame.len)
        return APP_RESULT_INVALID;
    for (size_t position = 0U; position < frame.len; ++position)
    {
        int high = APP_BRIDGE_Hex(port->line[2U + idLength + 2U * position]);
        int low = APP_BRIDGE_Hex(port->line[3U + idLength + 2U * position]);
        if (high < 0 || low < 0)
            return APP_RESULT_INVALID;
        frame.data[position] = (uint8_t)((high << 4) | low);
    }
    return port->ops->send(port->channel, &frame);
}

/*
- function: APP_BRIDGE_Init
- brief Initialize one channel's protocol parser and counters.
- Call before feeding bytes; the callback table must remain valid while the parser is used.
- param port : Writable bridge state to initialize.
- param channel : Channel identifier forwarded to configure and send callbacks.
- param ops : Persistent callback table for channel configuration and frame submission.
- return None.
*/
void APP_BRIDGE_Init(app_bridge_port_t *port, uint8_t channel, const app_bridge_ops_t *ops)
{
    memset(port, 0, sizeof(*port));
    port->channel = channel;
    port->ops = ops;
}

/*
- function: APP_BRIDGE_Reset
- brief Discard the partial command and clear pending and overflow-recovery state.
- Preserves channel callbacks, statistics and the pending identity-request flag.
- param port : Initialized bridge parser to reset.
- return None.
*/
void APP_BRIDGE_Reset(app_bridge_port_t *port)
{
    port->length = 0U;
    port->pending = false;
    port->dropping = false;
}

/*
- function: APP_BRIDGE_Service
- brief Execute or retry the parser's pending command.
- Busy retains the command for a later call; other results update counters and reset parsing.
- param port : Initialized bridge state to service from the main loop.
- return false while the callback is Busy; true if no command remains pending.
*/
bool APP_BRIDGE_Service(app_bridge_port_t *port)
{
    if (!port->pending)
        return true;
    app_result_t result = port->line[0] == s_configPrefix[0] ?
                              APP_BRIDGE_Configure(port) : APP_BRIDGE_Transmit(port);
    if (result == APP_RESULT_BUSY)
        return false;
    if (result == APP_RESULT_OK)
        ++port->accepted;
    else
        ++port->rejected;
    APP_BRIDGE_Reset(port);
    return true;
}

/*
- function: APP_BRIDGE_FeedFromUsb
- brief Consume USB stream bytes and dispatch complete configuration or frame commands.
- Commands may span packets; incomplete commands are retained even when all bytes are consumed.
- A short return indicates Busy; retry the unconsumed suffix after servicing the pending command.
- A question mark at the start of a command requests a channel-identity reply.
- param port : Initialized per-channel parser state.
- param data : Input bytes, borrowed only for this call.
- param length : Number of available input bytes.
- return Number of bytes consumed, including ignored or rejected input bytes.
*/
size_t APP_BRIDGE_FeedFromUsb(app_bridge_port_t *port, const uint8_t *data, size_t length)
{
    size_t consumed = 0U;
    if (!APP_BRIDGE_Service(port))
        return 0U;
    while (consumed < length)
    {
        char character = (char)data[consumed++];
        if (character == s_configPrefix[0])
        {
            if (port->length != 0U || port->dropping)
                ++port->rejected;
            APP_BRIDGE_Reset(port);
            port->line[port->length++] = character;
            continue;
        }
        if (character == '\r' || character == '\n')
        {
            if (!port->dropping && port->length != 0U)
            {
                port->pending = true;
                if (!APP_BRIDGE_Service(port))
                    break;
            }
            else
                APP_BRIDGE_Reset(port);
            continue;
        }
        if (port->dropping)
            continue;
        if (port->length == 0U)
        {
            if (character == '?')
                port->identifyRequested = true;
            if (character != 's' && character != 'S' && character != 'e' && character != 'E')
                continue;
        }
        if (port->length == APP_BRIDGE_LINE_MAX)
        {
            ++port->rejected;
            port->dropping = true;
            continue;
        }
        port->line[port->length++] = character;
        if (port->line[0] == s_configPrefix[0] && port->length >= sizeof(s_configPrefix) &&
            (character == 'N' || character == 'E'))
        {
            port->pending = true;
            if (!APP_BRIDGE_Service(port))
                break;
        }
    }
    return consumed;
}

/*
- function: APP_BRIDGE_Format
- brief Format a received CAN frame as an ASCII CDC report.
- The FD prefix reflects the frame flag; output ends with CR and is not NUL-terminated.
- param frame : Input frame with a valid identifier, DLC and matching payload length.
- param report : Caller-owned output buffer of at least APP_BRIDGE_REPORT_MAX bytes.
- return Number of report bytes written, or 0 if frame fields are inconsistent.
*/
size_t APP_BRIDGE_Format(const app_can_frame_t *frame, uint8_t report[APP_BRIDGE_REPORT_MAX])
{
    size_t length = 0U;
    if (frame->dlc > 15U || frame->len != APP_BRIDGE_DlcToLength(frame->dlc) ||
        (!frame->fd && frame->dlc > 8U) || frame->id > (frame->extended ? 0x1FFFFFFFU : 0x7FFU))
        return 0U;
    if (frame->fd)
    {
        report[length++] = 'F';
        report[length++] = 'D';
    }
    report[length++] = frame->extended ? 'e' : 's';
    uint8_t digits = frame->extended ? 8U : 3U;
    for (uint8_t position = digits; position != 0U; --position)
        report[length++] = (uint8_t)s_hex[(frame->id >> ((position - 1U) * 4U)) & 15U];
    report[length++] = (uint8_t)s_hex[frame->dlc];
    for (uint8_t position = 0U; position < frame->len; ++position)
    {
        report[length++] = (uint8_t)s_hex[frame->data[position] >> 4U];
        report[length++] = (uint8_t)s_hex[frame->data[position] & 15U];
    }
    report[length++] = '\r';
    return length;
}

/*
- function: APP_BRIDGE_FormatIdentity
- brief Format a physical CAN channel identity reply.
- Produces #CAN0 or #CAN1 followed by CR, without a terminating NUL.
- param channel : Physical channel index, 0 or 1; caller must supply a valid index.
- param report : Caller-owned output buffer of at least APP_BRIDGE_REPORT_MAX bytes.
- return Number of reply bytes written, including CR.
*/
size_t APP_BRIDGE_FormatIdentity(uint8_t channel, uint8_t report[APP_BRIDGE_REPORT_MAX])
{
    static const char prefix[] = "#CAN";
    memcpy(report, prefix, sizeof(prefix) - 1U);
    report[sizeof(prefix) - 1U] = (uint8_t)('0' + channel);
    report[sizeof(prefix)] = '\r';
    return sizeof(prefix) + 1U;
}