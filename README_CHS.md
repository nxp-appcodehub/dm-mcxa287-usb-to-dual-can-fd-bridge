# NXP Application Code Hub

[English](README.md)

[![NXP 标志](https://mcuxpresso.nxp.com/static/icon/nxp-logo-color.svg)](https://www.nxp.com)

## 基于 FRDM-MCXA287 的 USB 转双路 CAN/CAN FD 桥接器

*本演示在 FRDM-MCXA287 开发板上实现了两路相互独立的 USB CDC 转 CAN/CAN FD 通道。*

![FRDM-MCXA287 USB 转双路 CAN 硬件实物图](images/Hardware_photo.png)

本项目使用 MCUXpresso SDK 实现 USB 转双路 CAN 桥接器。原生高速 USB 复合设备提供两个 CDC ACM 虚拟串口：CDC0 连接 CAN0，CDC1 连接 CAN1。每个通道均具有独立的配置、发送队列和接收处理机制。

### 概述

- MCU 开发板：FRDM-MCXA287，运行不带 RTOS 的裸机固件。
- USB 接口：使用 J16 连接器上的原生 USB1 高速接口，提供两个 CDC ACM 端口，VID/PID 为 `1FC9:00A3`。
- CAN 接口：两个 FlexCAN 控制器，支持经典 CAN、CAN FD、11 位标准标识符、29 位扩展标识符，以及最长 64 字节的数据载荷。
- 独立通道配置：仲裁速率支持 100/250/500/800 kbit/s 和 1 Mbit/s；HTML GUI 提供 2/4/5/8/10 Mbit/s 的 FD 数据速率选项，但须遵守下述硬件限制。
- 主机接口：提供 ASCII 命令协议，以及通过桌面版 Chrome 或 Edge 的 Web Serial 功能运行的独立 [HTML GUI](pc_gui_html/MCXUSBtoCAN_GUI.html)。GUI 支持运行时配置、收发记录、筛选和 CSV 导出。
- 默认配置：仲裁速率为 500 kbit/s，FD 数据速率为 2 Mbit/s；在主机配置通道之前，使用经典 CAN 发送。
- 调试输出：开发板调试 UART 使用 115200 波特率、8 位数据位、无校验和 1 位停止位。CDC 端口传输协议数据，不输出调试信息。

CAN0 与 CAN1 之间不会自动转发数据。当前未实现 RTR 帧、固件生成的 CAN 时间戳和协议确认应答。

> 重要提示：原装 TJA1057BTK 收发器规定的 CAN FD 时序最高支持 5 Mbit/s。已记录的高速率测试所用硬件将两个收发器均替换为 TJA1462ATK/0Z，后者在数据手册规定的条件下最高支持 8 Mbit/s。10 Mbit/s 配置属于实验性设置，既超出了 MCU SDK 声明的 8 Mbit/s 能力，也超出了替换收发器的保证范围。短时测试成功并不意味着硬件额定指标有所提升。

相关资料：[FRDM-MCXA287 开发板信息](https://www.nxp.com/design/design-center/development-boards-and-designs/FRDM-MCXA287)和 [NXP USB 转 CAN 参考应用](https://github.com/NXP-APPCODEHUB/an-usb-to-can-adaptor-mcxn947)

#### 开发板：[FRDM-MCXA287](https://www.nxp.com/design/design-center/development-boards-and-designs/FRDM-MCXA287)

#### 类别：工业

#### 外设：USB、CAN

#### 工具链：VS Code

## 目录

1. [软件](#1-软件)
2. [硬件](#2-硬件)
3. [设置](#3-设置)
4. [结果](#4-结果)
5. [版本说明](#5-版本说明)

## 1. 软件

- [MCUXpresso for Visual Studio Code](https://www.nxp.com/design/design-center/software/development-software/mcuxpresso-software-and-tools-/mcuxpresso-for-visual-studio-code:MCUXPRESSO-VSC)。
- 适用于 FRDM-MCXA287 的 MCUXpresso SDK 26.6.0，可通过 [MCUXpresso SDK Builder](https://mcuxpresso.nxp.com/en/welcome) 获取。
- Arm GNU Toolchain 14.2.Rel1。本项目为独立式（freestanding）CMake 应用，使用 `debug` 构建配置。
- 运行 HTML GUI 需要支持 Web Serial 的桌面版 Chrome 或 Edge。HTML 文件自包含，无需 Python、后端服务或 CDN。
- 可选的硬件互操作性测试工具：Python、`pyserial`、`python-can`、PEAK PCAN-Basic 驱动程序、PCAN-USB PC 软件和 PCAN-USB FD 适配器。

工具安装与配置方法请参阅 [MCUXpresso for VS Code 入门指南](https://www.nxp.com/design/training/getting-started-with-mcuxpresso-for-visual-studio-code:TIP-GETTING-STARTED-WITH-MCUXPRESSO-FOR-VS-CODE)。

## 2. 硬件

- 1 块 FRDM-MCXA287 开发板，无需扩展板。
- 用于板载 MCU-Link 编程/调试接口和原生 USB 连接器 J16 的 USB 数据线。
- 一台运行桌面版 Chrome 或 Edge 的 PC。
- 每条待测总线均需一个处于工作状态的 CAN/CAN FD 对端节点，例如 PCAN-USB FD 适配器。也可将 CAN0 与 CAN1 连接，进行双节点功能检查。
- CAN 连接线、公共地、合适的开发板/收发器 5 V 电源，以及每条物理总线两端各一个 120 欧姆终端电阻，总计只能有两个。

开发板原装器件及信号映射如下：

| 通道   | MCU TXD | MCU RXD | 收发器控制信号 | CAN 连接器                                        | 原装收发器          |
| ---- | ------- | ------- | ------- | ---------------------------------------------- | -------------- |
| CAN0 | P1_18   | P1_19   | P2_28   | J14（引脚 1 CAN0_H，引脚 2 CAN0_L，引脚 3 5V0，引脚 4 GND） | U14，TJA1057BTK |
| CAN1 | P1_17   | P1_16   | P2_29   | J20（引脚 1 CAN0_H，引脚 2 CAN0_L，引脚 3 5V0，引脚 4 GND） | U13，TJA1057BTK |

CAN 信号使用 ALT11 复用功能。两个收发器控制信号均有外部 100 千欧下拉电阻，固件将其驱动为低电平以进入正常模式（Normal）。高电平会使原装 TJA1057 进入静默模式（Silent），或使替换后的 TJA1462 进入待机模式（Standby）。CAN1 控制信号与 Arduino D8 共用；运行期间，连接的扩展板不得将 D8 驱动为高电平。

开发板原理图中，每个通道均包含一个 120 欧姆终端电阻：CAN0 为 R148，CAN1 为 R147。配置总线终端时须将这些电阻计入。保持 MCU-Link CAN0 连接位 R133/R134/R142 的默认不装配（DNP）状态，避免另一个控制器驱动同一收发器。接线前，请对照开发板原理图和实际 PCB 确认连接器引脚方向；切勿将 MCU TXD/RXD 直接连接至 CANH/CANL。

已记录的改装开发板测试在两个通道上均使用 TJA1462ATK/0Z，VCC 为 5 V，VIO 为 3.3 V，线缆长度为 20 cm，且两端均配置终端电阻。电气和时序限制请参阅 [TJA1057 数据手册](https://www.nxp.com/docs/en/data-sheet/TJA1057.pdf)和 [TJA1462 数据手册](https://www.nxp.com/docs/en/data-sheet/TJA1462.pdf)。TJA1462A 的 8 Mbit/s 时序条件要求 VCC 为 4.75-5.25 V。

## 3. 设置

### 3.1 硬件连接

1. 短接 FRDM-MCXA287 上的 JP1，以禁用 MCU-Link CAN 桥接功能。
2. 将板载 MCU-Link USB 连接器连接至 PC，用于编程和可选的调试 UART 输出。
3. 将原生 USB 连接器 **J16** 连接至主机 PC，以提供两个 CDC 桥接端口。仅连接 MCU-Link 并不会提供这两个端口。
4. 将 J14 上的 CAN0 和/或 J20 上的 CAN1 连接至目标 CAN 总线，并连接公共地。发送前请确认供电和终端电阻配置正确。
5. 进行 CAN0 到 CAN1 的检查时，将 CANH 连接至 CANH、CANL 连接至 CANL、地连接至地，并为两个通道配置兼容的仲裁和数据时序。

![FRDM-MCXA287 USB 转双路 CAN 硬件](images/Example_USB_to_Dual_CAN.jpg)

### 3.2 构建与下载固件

1. 安装第 1 节列出的 MCUXpresso for VS Code、Arm GNU 工具链和 FRDM-MCXA287 SDK。
2. 在 VS Code 中打开本项目文件夹，确认 MCUXpresso 已识别项目及其 SDK/工具链关联。
3. 选择 `debug` 配置，然后使用 **Build Project** 构建项目。
4. 使用 **Debug** 或扩展的烧录操作，通过板载 MCU-Link 调试探针下载固件。
5. 运行应用程序。启动时无需等待 UART 按键输入。可选用 115200 8N1 参数监视 MCU-Link 调试 UART。

构建将在项目根目录生成 `dm_mcxa287_usb_cdc_to_dual_can.elf`、`.hex` 和 `.bin` 文件。

两个 CAN 控制器均使用 80 MHz 输入时钟，该时钟由外部 24 MHz 晶振和运行于 240 MHz 的 PLL1 产生，再由 CAN 本地时钟进行三分频。本应用使用 `BOARD_GetCANClockHz()`，因为此硬件上的 CAN 时钟多路选择器选项 6 提供未经分频的 PLL1 时钟。运行时重新配置只会恢复所选通道的 CAN 时钟控制设置，不会改变另一个通道或共享的 PLL1 分频器。

> 注意：[mcux_config.h](applications/mcux_config.h) 中的实验性覆盖配置 `CONFIG_FLEXCAN_MAX_CANFD_BITRATE=10000000U` 允许配置最高 10 Mbit/s 的时序。器件原有的 8 Mbit/s 能力声明保持不变，时序检查和 SDK 断言也仍然启用。此覆盖配置不构成硬件性能保证。

### 3.3 运行 HTML GUI

1. 在桌面版 Chrome 或 Edge 中打开 [pc_gui_html/MCXUSBtoCAN_GUI.html](pc_gui_html/MCXUSBtoCAN_GUI.html)。如果浏览器策略禁止本地文件使用 Web Serial，可通过 localhost 或 HTTPS 提供同一目录。移动端浏览器不支持作为串口主机。
2. 关闭占用桥接器 CDC 端口的其他应用程序或串口监视器。
3. 为每个通道点击 **Connect**，并在浏览器提示时授权访问两个 CDC 端口。对于此前已授权且已连接、VID/PID 匹配 `1FC9:00A3` 的端口，页面加载或 USB 插入时可自动重新连接；首次授权仍需要用户交互。
4. 检查是否显示 **Verified physical CAN0** 和 **Verified physical CAN1**。GUI 发送 `?`，并根据固件返回的 `#CAN0`/`#CAN1` 识别和配对物理通道。COM 端口编号和浏览器发现顺序不能作为可靠的标识。
5. 选择经典 CAN 或 CAN FD，并分别配置各通道的仲裁/数据速率。FD 模式建议先使用 500 kbit/s 仲裁速率和 2 Mbit/s 数据速率，并与对端节点保持一致。
6. 点击 **Apply** 提交待应用的设置，此操作不会发送 CAN 帧，也不会关闭 CDC。重新配置会短暂地重新初始化所选 CAN 控制器，并清空其 RX 队列；请先停止不允许丢帧的通信。
7. 输入标识符和十六进制载荷，选择标准或扩展格式，然后使用 **Send Classic** 或 **Send FD** 发送。这两个按钮也会在发送帧之前提交待应用的设置。
8. 查看接收记录，按需筛选，并将筛选后的记录导出为 CSV。暂停记录显示仅停止更新界面，不会停止串口接收。

经典 CAN 的载荷长度限制为 0-8 字节。CAN FD 的合法载荷长度为 0-8、12、16、20、24、32、48 和 64 字节。当配置的数据速率高于仲裁速率时，启用位速率切换（BRS）；两者相等时，使用不带 BRS 的 FD 帧。

> 重要提示：**Submitted** 状态和 GUI 中的 Tx 条目仅表示字节已写入 CDC，并不表示 CAN 控制器已接受设置，也不表示对端已收到帧。协议不提供配置确认或 CAN 发送完成应答。请在接收节点确认送达情况。旧版固件可能不会响应通道身份查询，也可能不接受高速率设置。

![HTML GUI](images/PC_HTML_TOOL.png)

### 3.4 ASCII 命令协议

每个 CDC 数据流仅配置和访问与其配对的 CAN 控制器。USB 数据包边界并非命令分隔符。

| 操作    | 格式                                                                     |
| ----- | ---------------------------------------------------------------------- |
| 配置通道  | `MCXCAN<nominal decimal><SD or FD><data decimal>[P<permille>]<N or E>` |
| 查询身份  | 行首的 `?`                                                                |
| 身份应答  | `#CAN0<CR>` 或 `#CAN1<CR>`                                              |
| 发送标准帧 | `[FD]s<3 hex ID><1 hex DLC><payload hex><CR or LF>`                    |
| 发送扩展帧 | `[FD]e<8 hex ID><1 hex DLC><payload hex><CR or LF>`                    |
| 接收报告  | `[FD for actual FD frames]s/e<ID><DLC><payload><CR>`                   |

配置命令头为六字节的大写 ASCII 前缀 `MCXCAN`。仅参数之后末尾的 `N` 或 `E` 表示配置结束，无需行结束符；命令头中的 `N` 不会结束命令。每帧中的 `s` 或 `e` 用于选择该帧的标识符格式。通道配置决定发送时的 FD/BRS 行为；仅添加可选的 `FD` 文本前缀不会改变该行为。支持混合接收经典 CAN 和 CAN FD 帧。

> 兼容性：仅支持 `MCXCAN` 配置命令，不再接受旧版 `IAR`/`I` 命令。固件与 HTML GUI 必须配套升级，其他客户端也需使用新前缀。新版 HTML GUI 不兼容要求旧前缀的固件。

例如，先配置 500 kbit/s 仲裁速率和 2 Mbit/s FD 数据速率，再发送标准标识符为 `0x123`、载荷为 `11 22` 的帧：

```text
MCXCAN500000FD2000000N
s12321122<LF>
```

发送配置时不要附加换行符。发送帧时，将 `<LF>` 替换为实际的换行字节。DLC 0-8 直接对应字节数；DLC 9/A/B/C/D/E/F 分别对应 12/16/20/24/32/48/64 字节。可选的 `P` 配置字段用于以千分比指定数据采样点，主要面向时序测试；GUI 不发送该字段。

### 3.5 PCAN 互操作性与时序

当标称速率为 1 Mbit/s 时，固件使用 75% 采样点和预分频值 1；其他标称速率沿用 SDK 的 80% 采样点。PCAN 使用 80 MHz 时钟、1 Mbit/s 速率时，已验证的标称位时序参数为 `nom_brp=1`、`nom_tseg1=59`、`nom_tseg2=20` 和 `nom_sjw=20`。采用较粗粒度的预分频值 10 时，即使标称采样点百分比相同，仍出现了错误。

| FD 数据速率        | 80 MHz 时每比特的时间量子数 | 数据采样点 | SJW（时间量子数） |
| -------------- | ----------------- | ----- | ---------- |
| 2 Mbit/s       | 40                | 75%   | 10         |
| 4 Mbit/s       | 20                | 75%   | 5          |
| 5 Mbit/s       | 16                | 75%   | 4          |
| 8 Mbit/s       | 10                | 80%   | 2          |
| 10 Mbit/s（实验性） | 8                 | 75%   | 2          |

![FRDM-MCXA287 连接 PCAN](images/FRDM-MCXA287%20connected%20with%20PCAN.jpg)

![HTML 工具与 PCAN View](images/PC_HTML_TOOL_AND_PCAN_VIEW.png)

## 4. 结果

### 4.1 预期运行效果

烧录固件并连接 J16 后，主机将枚举出两个 CDC 端口。HTML GUI 会验证物理通道身份，并独立显示 CAN0 和 CAN1 的通信数据。进行 CAN0 到 CAN1 的检查时，若设置兼容，通过一个通道发送的帧会作为接收帧出现在另一个通道。这是物理总线通信，并非自动内部转发。

### 4.2 硬件验证

本演示已完成测试，共有 16 个测试用例通过，双向累计成功接收 1,600 帧：

| 模式     | 仲裁速率     | 数据速率                           | 载荷模式                                   | 记录结果           |
| ------ | -------- | ------------------------------ | -------------------------------------- | -------------- |
| 经典 CAN | 1 Mbit/s | 不适用                            | 8 字节递增数据                               | 双向均通过          |
| CAN FD | 1 Mbit/s | 2、4、5、8 Mbit/s 及实验性的 10 Mbit/s | 8 字节递增数据、64 字节递增数据，以及 64 字节 55/AA 交替数据 | 各速率和载荷模式下双向均通过 |

每个测试用例在每个方向上均发送 50 帧。CSV 记录显示，本次测试未出现丢帧、载荷错误或 PCAN 错误帧。这些是使用改装 TJA1462A 开发板取得的历史结果，并非本次重新执行的测试，也不代表持续负载、双总线、环境或量产资格验证。它们不能证明原装 TJA1057 硬件满足 8/10 Mbit/s 要求，也不能保证实验性的 10 Mbit/s 工作性能。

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
