# NXP Application Code Hub

[中文版](README_CHS.md)

[![NXP logo](https://mcuxpresso.nxp.com/static/icon/nxp-logo-color.svg)](https://www.nxp.com)

## USB to Dual CAN/CAN FD Bridge on FRDM-MCXA287

*This demo showcases two independent USB CDC-to-CAN/CAN FD channels on the FRDM-MCXA287 development board.*

![FRDM-MCXA287 USB to Dual CAN Hardware Photo](images/Hardware_photo.png)

This project implements a USB-to-dual-CAN bridge using the MCUXpresso SDK. A native high-speed USB composite device exposes two CDC ACM virtual serial ports: CDC0 connects to CAN0 and CDC1 connects to CAN1. Each channel has independent configuration, transmit queues, and receive handling.

### Overview

- MCU board: FRDM-MCXA287, running bare-metal firmware without an RTOS.
- USB interface: native USB1 High-Speed on connector J16, with two CDC ACM ports and VID/PID `1FC9:00A3`.
- CAN interface: two FlexCAN controllers supporting Classical CAN, CAN FD, 11-bit standard identifiers, 29-bit extended identifiers, and payloads up to 64 bytes.
- Independent channel settings: arbitration rates of 100/250/500/800 kbit/s and 1 Mbit/s; the HTML GUI offers FD data rates of 2/4/5/8/10 Mbit/s, subject to the hardware limits below.
- Host interface: an ASCII command protocol and a standalone [HTML GUI](pc_gui_html/MCXUSBtoCAN_GUI.html) using Web Serial in desktop Chrome or Edge. The GUI supports runtime configuration, transmit/receive traces, filtering, and CSV export.
- Default settings: 500 kbit/s arbitration, 2 Mbit/s FD data rate, and Classical CAN transmission until the host configures the channel.
- Debug output: board debug UART at 115200 baud, 8 data bits, no parity, and 1 stop bit. CDC ports carry protocol data, not debug messages.

There is no automatic forwarding between CAN0 and CAN1. RTR frames, firmware-generated CAN timestamps, and protocol acknowledgements are not implemented.

> Important: The stock TJA1057BTK transceivers specify CAN FD timing up to 5 Mbit/s. The hardware used for the recorded high-rate tests had both transceivers replaced with TJA1462ATK/0Z, specified up to 8 Mbit/s under datasheet conditions. The 10 Mbit/s setting is experimental and exceeds both the MCU SDK's 8 Mbit/s capability declaration and the replacement transceiver's guarantee. Successful short tests do not establish a new hardware rating.

Related material: [FRDM-MCXA287 board information](https://www.nxp.com/design/design-center/development-boards-and-designs/FRDM-MCXA287) and the [NXP USB-to-CAN reference application](https://github.com/NXP-APPCODEHUB/an-usb-to-can-adaptor-mcxn947)

#### Boards: [FRDM-MCXA287](https://www.nxp.com/design/design-center/development-boards-and-designs/FRDM-MCXA287)

#### Categories: Industrial

#### Peripherals: USB, CAN

#### Toolchains: VS Code

## Table of Contents

1. [Software](#1-software)
2. [Hardware](#2-hardware)
3. [Setup](#3-setup)
4. [Results](#4-results)
5. [FAQs](#5-faqs)
6. [Support](#6-support)
7. [Release Notes](#7-release-notes)

## 1. Software

- [MCUXpresso for Visual Studio Code](https://www.nxp.com/design/design-center/software/development-software/mcuxpresso-software-and-tools-/mcuxpresso-for-visual-studio-code:MCUXPRESSO-VSC).
- MCUXpresso SDK 26.6.0 for FRDM-MCXA287, available through [MCUXpresso SDK Builder](https://mcuxpresso.nxp.com/en/welcome).
- Arm GNU Toolchain 14.2.Rel1. The project is a freestanding CMake application with the `debug` build configuration.
- Desktop Chrome or Edge with Web Serial support for the HTML GUI. The HTML file is self-contained and does not require Python, a backend, or a CDN.
- Optional hardware interoperability tests: Python, `pyserial`, `python-can`, the PEAK PCAN-Basic driver, PCAN-USB PC software and a PCAN-USB FD adapter.

For tool setup, see [Getting Started with MCUXpresso for VS Code](https://www.nxp.com/design/training/getting-started-with-mcuxpresso-for-visual-studio-code:TIP-GETTING-STARTED-WITH-MCUXPRESSO-FOR-VS-CODE).

## 2. Hardware

- 1x FRDM-MCXA287 board. No expansion board is required.
- USB data cables for the onboard MCU-Link programming/debug connection and the native USB connector J16.
- A PC running desktop Chrome or Edge.
- An active CAN/CAN FD peer, such as a PCAN-USB FD adapter, for each bus being tested. Alternatively, connect CAN0 to CAN1 for a two-node functional check.
- CAN wiring, common ground, appropriate 5 V board/transceiver power, and exactly two 120 ohm end terminations per physical bus.

The original board population and signal mapping are:

| Channel | MCU TXD | MCU RXD | Transceiver control | CAN connector                                      | Original transceiver |
| ------- | ------- | ------- | ------------------- | -------------------------------------------------- | -------------------- |
| CAN0    | P1_18   | P1_19   | P2_28               | J14 (Pin1 CAN0_H, Pin2 CAN0_L, Pin3 5V0, Pin4 GND) | U14, TJA1057BTK      |
| CAN1    | P1_17   | P1_16   | P2_29               | J20 (Pin1 CAN0_H, Pin2 CAN0_L, Pin3 5V0, Pin4 GND) | U13, TJA1057BTK      |

The CAN signals use ALT11. Both transceiver control signals have external 100 kohm pull-downs, and firmware drives them low for Normal mode. High selects Silent mode on the original TJA1057 or Standby on the replacement TJA1462. The CAN1 control signal is shared with Arduino D8; an attached shield must not drive D8 high during operation.

The board schematic includes a 120 ohm termination on each channel: R148 for CAN0 and R147 for CAN1. Account for these when terminating the bus. Keep the MCU-Link CAN0 links R133/R134/R142 in their default DNP state to avoid another controller driving the same transceiver. Check connector pin orientation against the board schematic and actual PCB before wiring; do not connect MCU TXD/RXD directly to CANH/CANL.

The recorded modified-board tests used TJA1462ATK/0Z on both channels, VCC 5 V, VIO 3.3 V, a 20 cm cable, and termination at both ends. See the [TJA1057 datasheet](https://www.nxp.com/docs/en/data-sheet/TJA1057.pdf) and [TJA1462 datasheet](https://www.nxp.com/docs/en/data-sheet/TJA1462.pdf) for electrical and timing limits. The TJA1462A 8 Mbit/s timing conditions include VCC 4.75-5.25 V.

## 3. Setup

### 3.1 Hardware connection

1. Shorted JP1 on FRDM-MCXA287 to disable the MCU-Link CAN bridge feature.
2. Connect the onboard MCU-Link USB connector to the PC for programming and optional debug UART output.
3. Connect native USB connector **J16** to the host PC for the two CDC bridge ports. The MCU-Link connection alone does not provide these ports.
4. Connect CAN0 on J14 and/or CAN1 on J20 to the intended CAN bus, including common ground. Verify power and termination before transmitting.
5. For a CAN0-to-CAN1 check, connect CANH to CANH, CANL to CANL, and ground to ground. Configure both channels for compatible arbitration and data timing.

![FRDM-MCXA287 USB to Dual CAN Hardware](images/Example_USB_to_Dual_CAN.jpg)

### 3.2 Build and download firmware

1. Install MCUXpresso for VS Code, the Arm GNU toolchain, and the FRDM-MCXA287 SDK listed in Section 1.
2. Open this project folder in VS Code and confirm that MCUXpresso recognizes the project and its SDK/toolchain associations.
3. Select the `debug` configuration and use **Build Project**.
4. Use **Debug** or the extension's flash action with the onboard MCU-Link probe to download the firmware.
5. Run the application. Startup does not wait for a UART key. Optionally monitor the MCU-Link debug UART at 115200 8N1.

The build produces `dm_mcxa287_usb_cdc_to_dual_can.elf`, `.hex`, and `.bin` in the project root.

Both CAN controllers use an 80 MHz input clock from the external 24 MHz crystal and PLL1 at 240 MHz, with a local CAN divider of three. The application uses `BOARD_GetCANClockHz()` because CAN mux 6 supplies undivided PLL1 on this hardware. Runtime reconfiguration restores only the selected channel's CAN clock controls, without changing the other channel or the shared PLL1 divider.

> Note: The experimental `CONFIG_FLEXCAN_MAX_CANFD_BITRATE=10000000U` override in [mcux_config.h](applications/mcux_config.h) permits timing configuration through 10 Mbit/s. The device's original 8 Mbit/s capability declaration remains unchanged, and timing checks and SDK assertions remain enabled. This override is not a hardware guarantee.

### 3.3 Run the HTML GUI

1. Open [pc_gui_html/MCXUSBtoCAN_GUI.html](pc_gui_html/MCXUSBtoCAN_GUI.html) in desktop Chrome or Edge. If browser policy blocks Web Serial for local files, serve the same directory through localhost or HTTPS. Mobile browsers are not supported serial hosts.
2. Close other applications or serial monitors that own the bridge's CDC ports.
3. Click **Connect** for each channel and authorize the two CDC ports when the browser prompts. Previously authorized, connected ports matching `1FC9:00A3` can reconnect automatically on page load or USB insertion; the first permission grant still requires user interaction.
4. Check for **Verified physical CAN0** and **Verified physical CAN1**. The GUI sends `?` and uses the firmware's `#CAN0`/`#CAN1` reply to pair the physical channels. COM-port numbering and browser discovery order are not reliable identifiers.
5. Select Classical CAN or CAN FD and configure arbitration/data rates independently for each channel. Start with 500 kbit/s arbitration and 2 Mbit/s data for FD, matching the peer node.
6. Click **Apply** to submit pending settings without sending a CAN frame or closing CDC. Reconfiguration briefly reinitializes the selected CAN controller and clears its RX queue; stop loss-sensitive traffic first.
7. Enter an identifier and hexadecimal payload, select standard or extended format, and use **Send Classic** or **Send FD**. These buttons also submit pending settings before the frame.
8. Observe the receive trace, filter records as needed, and export the filtered trace as CSV. Pausing the trace pauses display updates, not serial reception.

Classical CAN payloads are limited to 0-8 bytes. Legal CAN FD payload lengths are 0-8, 12, 16, 20, 24, 32, 48, and 64 bytes. Bit-rate switching is enabled when the configured data rate exceeds the arbitration rate; equal rates use FD without BRS.

> Important: **Submitted** and GUI Tx entries mean bytes were written to CDC, not that the CAN controller accepted the settings or a peer received the frame. The protocol has no configuration or CAN-completion acknowledgement. Confirm delivery at the receiving node. Older firmware may not answer the channel identity query or accept the high-rate settings.

![HTML GUI](images/PC_HTML_TOOL.png)

### 3.4 ASCII command protocol

Each CDC stream configures and addresses only its paired CAN controller. USB packet boundaries do not delimit commands.

| Operation           | Format                                                                 |
| ------------------- | ---------------------------------------------------------------------- |
| Configure channel   | `MCXCAN<nominal decimal><SD or FD><data decimal>[P<permille>]<N or E>` |
| Query identity      | `?` at the start of a line                                             |
| Identity reply      | `#CAN0<CR>` or `#CAN1<CR>`                                             |
| Send standard frame | `[FD]s<3 hex ID><1 hex DLC><payload hex><CR or LF>`                    |
| Send extended frame | `[FD]e<8 hex ID><1 hex DLC><payload hex><CR or LF>`                    |
| Receive report      | `[FD for actual FD frames]s/e<ID><DLC><payload><CR>`                   |

The configuration header is the six-byte, uppercase ASCII prefix `MCXCAN`. Only the final `N` or `E` after the parameters completes configuration without a line terminator; the `N` in the header does not. The individual frame's `s` or `e` selects its identifier format. Channel configuration determines outgoing FD/BRS behavior; an optional `FD` text prefix alone does not change it. Mixed Classical CAN/FD reception is supported.

> Compatibility: Only `MCXCAN` configuration commands are supported. Update the firmware and HTML GUI together, and update any other clients to use the new prefix. The updated HTML GUI is not compatible with firmware that requires the old prefix.

For example, configure 500 kbit/s arbitration with 2 Mbit/s FD data, then send standard ID `0x123` with payload `11 22`:

```text
MCXCAN500000FD2000000N
s12321122<LF>
```

Send the configuration without a newline. Replace `<LF>` with an actual line-feed byte for the frame. DLC 0-8 maps directly to bytes; DLC 9/A/B/C/D/E/F maps to 12/16/20/24/32/48/64 bytes. The optional `P` configuration field requests a data sample point in permille and is intended for timing tests; the GUIs do not send it.

### 3.5 PCAN interoperability and timing

At 1 Mbit/s nominal, the firmware uses a 75% sample point and prescaler 1; other nominal rates retain the SDK's 80% sample point. For PCAN with an 80 MHz clock at 1 Mbit/s, the verified nominal parameters are `nom_brp=1`, `nom_tseg1=59`, `nom_tseg2=20`, and `nom_sjw=20`. A coarser prescaler-10 configuration produced errors despite using the same nominal sample percentage.

| FD data rate            | Quanta per bit at 80 MHz | Data sample point | SJW in quanta |
| ----------------------- | ------------------------ | ----------------- | ------------- |
| 2 Mbit/s                | 40                       | 75%               | 10            |
| 4 Mbit/s                | 20                       | 75%               | 5             |
| 5 Mbit/s                | 16                       | 75%               | 4             |
| 8 Mbit/s                | 10                       | 80%               | 2             |
| 10 Mbit/s, experimental | 8                        | 75%               | 2             |

![FRDM-MCXA287 connect with PCAN](images/FRDM-MCXA287%20connected%20with%20PCAN.jpg)

![HTML TOOL and PCAN View](images/PC_HTML_TOOL_AND_PCAN_VIEW.png)

## 4. Results

### 4.1 Expected operation

After programming and connecting J16, the host enumerates two CDC ports. The HTML GUI verifies the physical channel identities and independently displays CAN0 and CAN1 traffic. For a CAN0-to-CAN1 check with compatible settings, a frame sent through one channel appears as a received frame on the other. This is physical bus communication, not automatic internal forwarding.

### 4.2 Hardware verification

We tested this demo with 16 passing test cases and 1,600 successfully received frames across both directions:

| Mode          | Arbitration rate | Data rate                              | Payload patterns                                                         | Recorded result                                   |
| ------------- | ---------------- | -------------------------------------- | ------------------------------------------------------------------------ | ------------------------------------------------- |
| Classical CAN | 1 Mbit/s         | Not applicable                         | 8-byte incrementing                                                      | PASS in both directions                           |
| CAN FD        | 1 Mbit/s         | 2, 4, 5, 8, and experimental 10 Mbit/s | 8-byte incrementing, 64-byte incrementing, and 64-byte alternating 55/AA | PASS in both directions for each rate and pattern |

Each case sent 50 frames per direction. The CSV records no missing frames, bad payloads, or PCAN error frames in this run. These are historical results from the modified TJA1462A board, not newly executed tests or sustained-load, dual-bus, environmental, or production qualification. They do not qualify stock TJA1057 hardware for 8/10 Mbit/s or guarantee experimental 10 Mbit/s operation.

### Project Metadata

<!----- Boards ----->

[![Board badge](https://img.shields.io/badge/Board-FRDM--MCXA287-blue)](https://www.nxp.com/design/design-center/development-boards-and-designs/FRDM-MCXA287)

<!----- Categories ----->

[![Category badge](https://img.shields.io/badge/Category-INDUSTRIAL-yellowgreen)](https://mcuxpresso.nxp.com/appcodehub?category=industrial)

<!----- Peripherals ----->

[![Peripheral badge](https://img.shields.io/badge/Peripheral-USB-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=usb)
[![Peripheral badge](https://img.shields.io/badge/Peripheral-CAN-yellow)](https://mcuxpresso.nxp.com/appcodehub?peripheral=can)

<!----- Toolchains ----->

[![Toolchain badge](https://img.shields.io/badge/Toolchain-VS%20CODE-orange)](https://mcuxpresso.nxp.com/appcodehub?toolchain=vscode)

[![Follow us on Youtube](https://img.shields.io/badge/Youtube-Follow%20us%20on%20Youtube-red.svg)](https://www.youtube.com/NXP_Semiconductors)
[![Follow us on LinkedIn](https://img.shields.io/badge/LinkedIn-Follow%20us%20on%20LinkedIn-blue.svg)](https://www.linkedin.com/company/nxp-semiconductors)
[![Follow us on Facebook](https://img.shields.io/badge/Facebook-Follow%20us%20on%20Facebook-blue.svg)](https://www.facebook.com/nxpsemi/)
[![Follow us on Twitter](https://img.shields.io/badge/X-Follow%20us%20on%20X-black.svg)](https://x.com/NXP)

## 5. Release Notes

| Version | Description / Update                                                                                      | Date             |
|:-------:| --------------------------------------------------------------------------------------------------------- |:----------------:|
| 1.0     | Initial dual CDC-to-CAN/CAN FD demo documentation, HTML GUI setup, and recorded interoperability results. | December 2, 2026 |
