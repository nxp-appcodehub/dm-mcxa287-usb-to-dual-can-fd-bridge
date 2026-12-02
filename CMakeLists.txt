# CROSS COMPILER SETTING
set(CMAKE_SYSTEM_NAME Generic)
cmake_minimum_required(VERSION 3.10.0)

if (NOT DEFINED SdkRootDirPath)
    SET(SdkRootDirPath ${CMAKE_CURRENT_LIST_DIR})
endif()

include(${CMAKE_CURRENT_LIST_DIR}/config.cmake)
include(${SdkRootDirPath}/cmake/toolchain/toolchain.cmake)

# THE VERSION NUMBER
SET (MCUXPRESSO_CMAKE_FORMAT_MAJOR_VERSION 2)
SET (MCUXPRESSO_CMAKE_FORMAT_MINOR_VERSION 0)

include(ide_overrides.cmake OPTIONAL)

if(CMAKE_SCRIPT_MODE_FILE)
  message("${MCUXPRESSO_CMAKE_FORMAT_MAJOR_VERSION}")
  return()
endif()


set(CMAKE_EXECUTABLE_LIBRARY_PREFIX)
set(CMAKE_EXECUTABLE_LIBRARY_SUFFIX)

# CURRENT DIRECTORY
set(ProjDirPath ${CMAKE_CURRENT_SOURCE_DIR})

set(EXECUTABLE_OUTPUT_PATH ${ProjDirPath}/${CMAKE_BUILD_TYPE})
set(LIBRARY_OUTPUT_PATH ${ProjDirPath}/${CMAKE_BUILD_TYPE})


get_filename_component(PROJECT_DIRECTORY_NAME "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
project(${PROJECT_DIRECTORY_NAME})

enable_language(ASM)

set(MCUX_BUILD_TYPES debug)

set(EXECUTABLE_OUTPUT_PATH ${ProjDirPath})
set(LIBRARY_OUTPUT_PATH ${ProjDirPath})
set(MCUX_SDK_PROJECT_NAME ${PROJECT_NAME}.elf)

include(${ProjDirPath}/flags.cmake)

add_executable(${MCUX_SDK_PROJECT_NAME} 
"${ProjDirPath}/devices/MCX/MCXA/MCXA287/system_MCXA287.c"
"${ProjDirPath}/devices/MCX/MCXA/MCXA287/startup_MCXA287.c"
"${ProjDirPath}/devices/MCX/MCXA/MCXA577/drivers/fsl_clock.c"
"${ProjDirPath}/devices/MCX/MCXA/MCXA577/drivers/fsl_reset.c"
"${ProjDirPath}/board/board.c"
"${ProjDirPath}/board/clock_config.c"
"${ProjDirPath}/board/pin_mux.c"
"${ProjDirPath}/board/hardware_init.c"
"${ProjDirPath}/drivers/common/fsl_common.c"
"${ProjDirPath}/drivers/common/fsl_common_arm.c"
"${ProjDirPath}/drivers/flexcan/fsl_flexcan.c"
"${ProjDirPath}/drivers/gpio/fsl_gpio.c"
"${ProjDirPath}/drivers/inputmux/fsl_inputmux.c"
"${ProjDirPath}/drivers/lpuart/fsl_lpuart.c"
"${ProjDirPath}/drivers/mcx_spc/fsl_spc.c"
"${ProjDirPath}/components/assert/fsl_assert.c"
"${ProjDirPath}/components/debug_console_lite/fsl_debug_console.c"
"${ProjDirPath}/components/misc_utilities/fsl_syscall_stub.c"
"${ProjDirPath}/components/misc_utilities/fsl_sbrk.c"
"${ProjDirPath}/components/misc_utilities/fsl_memcpy.S"
"${ProjDirPath}/components/misc_utilities/fsl_memset.S"
"${ProjDirPath}/components/str/fsl_str.c"
"${ProjDirPath}/components/uart/fsl_adapter_lpuart.c"
"${ProjDirPath}/applications/main.c"
"${ProjDirPath}/applications/app_bridge.c"
"${ProjDirPath}/applications/app_can.c"
"${ProjDirPath}/applications/app_usb.c"
"${ProjDirPath}/applications/usb_device_descriptor.c"
"${ProjDirPath}/components/lists/fsl_component_generic_list.c"
"${ProjDirPath}/components/osa/fsl_os_abstraction_bm.c"
"${ProjDirPath}/middleware/usb/device/usb_device_ehci.c"
"${ProjDirPath}/middleware/usb/device/usb_device_dci.c"
"${ProjDirPath}/middleware/usb/device/usb_device_ch9.c"
"${ProjDirPath}/middleware/usb/device/class/usb_device_class.c"
"${ProjDirPath}/middleware/usb/device/class/usb_device_cdc_acm.c"
"${ProjDirPath}/middleware/usb/phy/usb_phy.c"
"${ProjDirPath}/applications/mcux_config.h"
"${ProjDirPath}/applications/mcuxsdk_version.h"
"${ProjDirPath}/applications/fsl_os_abstraction_config.h"
"${ProjDirPath}/applications/usb_device_config.h"
"${ProjDirPath}/devices/MCX/MCXA/MCXA287/fsl_device_registers.h"
"${ProjDirPath}/devices/MCX/MCXA/MCXA287/MCXA287.h"
"${ProjDirPath}/devices/MCX/MCXA/MCXA287/MCXA287_features.h"
"${ProjDirPath}/devices/MCX/MCXA/MCXA287/MCXA287_COMMON.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_ADC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_AHBSC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_AOI.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_CAN.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_CDOG.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_CMC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_CRC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_CTIMER.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_DEBUGMAILBOX.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_DIGTMP.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_DMA.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_EIM.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_ENET.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_ERM.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_ESPI.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_EWM.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_FLEXIO.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_FLEXSPI.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_FMC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_FMU.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_FREQME.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_GDET.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_GLIKEY.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_GPIO.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_I3C.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_INPUTMUX.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_ITRC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_LPCMP.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_LPDAC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_LPI2C.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_LPSPI.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_LPTMR.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_LPUART.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_MRCC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_OSTIMER.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_PKC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_PORT.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_RTC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_SCG.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_SECCON.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_SGI.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_SMARTDMA.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_SPC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_SYSCON.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_TENBASET_PHY.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_TRDC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_TRNG.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_TSI.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_USBHS.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_USBHSDCD.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_USBNC.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_USBPHY.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_UTICK.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_VBAT.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_VREF.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_WAKETIMER.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_WUU.h"
"${ProjDirPath}/devices/MCX/MCXA/periph4/PERI_WWDT.h"
"${ProjDirPath}/devices/MCX/MCXA/MCXA287/system_MCXA287.h"
"${ProjDirPath}/devices/MCX/MCXA/MCXA577/drivers/fsl_clock.h"
"${ProjDirPath}/devices/MCX/MCXA/MCXA577/drivers/fsl_inputmux_connections.h"
"${ProjDirPath}/devices/MCX/MCXA/MCXA577/drivers/fsl_reset.h"
"${ProjDirPath}/arch/arm/CMSIS/Core/Include/cmsis_compiler.h"
"${ProjDirPath}/arch/arm/CMSIS/Core/Include/cmsis_version.h"
"${ProjDirPath}/arch/arm/CMSIS/Core/Include/cmsis_gcc.h"
"${ProjDirPath}/arch/arm/CMSIS/Core/Include/m-profile/cmsis_gcc_m.h"
"${ProjDirPath}/arch/arm/CMSIS/Core/Include/core_cm33.h"
"${ProjDirPath}/arch/arm/CMSIS/Core/Include/m-profile/armv8m_mpu.h"
"${ProjDirPath}/arch/arm/CMSIS/Core/Include/tz_context.h"
"${ProjDirPath}/board/board.h"
"${ProjDirPath}/board/clock_config.h"
"${ProjDirPath}/board/pin_mux.h"
"${ProjDirPath}/applications/app.h"
"${ProjDirPath}/drivers/common/fsl_common.h"
"${ProjDirPath}/drivers/common/fsl_common_arm.h"
"${ProjDirPath}/drivers/flexcan/fsl_flexcan.h"
"${ProjDirPath}/drivers/gpio/fsl_gpio.h"
"${ProjDirPath}/drivers/inputmux/fsl_inputmux.h"
"${ProjDirPath}/drivers/lpuart/fsl_lpuart.h"
"${ProjDirPath}/drivers/mcx_spc/fsl_spc.h"
"${ProjDirPath}/drivers/port/fsl_port.h"
"${ProjDirPath}/components/assert/fsl_assert.h"
"${ProjDirPath}/components/debug_console_lite/fsl_debug_console.h"
"${ProjDirPath}/components/str/fsl_str.h"
"${ProjDirPath}/components/uart/fsl_adapter_uart.h"
)

target_include_directories(${MCUX_SDK_PROJECT_NAME} PRIVATE
    "${ProjDirPath}"
    "${ProjDirPath}/components/lists"
    "${ProjDirPath}/components/osa"
    "${ProjDirPath}/middleware/usb/include"
    "${ProjDirPath}/middleware/usb/device"
    "${ProjDirPath}/middleware/usb/device/class"
    "${ProjDirPath}/middleware/usb/phy"
    "${ProjDirPath}/devices/MCX/MCXA/MCXA287"
    "${ProjDirPath}/devices/MCX/MCXA/periph4"
    "${ProjDirPath}/devices/MCX/MCXA/MCXA577/drivers"
    "${ProjDirPath}/arch/arm/CMSIS/Core/Include"
    "${ProjDirPath}/arch/arm/CMSIS/Core/Include/m-profile"
    "${ProjDirPath}/applications"
    "${ProjDirPath}/board"
    "${ProjDirPath}/drivers/common"
    "${ProjDirPath}/drivers/flexcan"
    "${ProjDirPath}/drivers/gpio"
    "${ProjDirPath}/drivers/inputmux"
    "${ProjDirPath}/drivers/lpuart"
    "${ProjDirPath}/drivers/mcx_spc"
    "${ProjDirPath}/drivers/port"
    "${ProjDirPath}/components/assert"
    "${ProjDirPath}/components/debug_console_lite"
    "${ProjDirPath}/components/str"
    "${ProjDirPath}/components/uart"
)


IF(NOT DEFINED TARGET_LINK_SYSTEM_LIBRARIES)  
    SET(TARGET_LINK_SYSTEM_LIBRARIES "-lm -lc -lgcc -lnosys")  
ENDIF()  

TARGET_LINK_LIBRARIES(${MCUX_SDK_PROJECT_NAME} PRIVATE -Wl,--start-group)

target_link_libraries(${MCUX_SDK_PROJECT_NAME} PRIVATE ${TARGET_LINK_SYSTEM_LIBRARIES})

TARGET_LINK_LIBRARIES(${MCUX_SDK_PROJECT_NAME} PRIVATE -Wl,--end-group)

ADD_CUSTOM_COMMAND(TARGET ${MCUX_SDK_PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -Obinary "$<TARGET_FILE:${MCUX_SDK_PROJECT_NAME}>" "${EXECUTABLE_OUTPUT_PATH}/${PROJECT_NAME}.bin"
    COMMAND ${CMAKE_OBJCOPY} -Oihex "$<TARGET_FILE:${MCUX_SDK_PROJECT_NAME}>" "${EXECUTABLE_OUTPUT_PATH}/${PROJECT_NAME}.hex"
    BYPRODUCTS "${EXECUTABLE_OUTPUT_PATH}/${PROJECT_NAME}.bin" "${EXECUTABLE_OUTPUT_PATH}/${PROJECT_NAME}.hex"
    VERBATIM
)

set_target_properties(${MCUX_SDK_PROJECT_NAME} PROPERTIES ADDITIONAL_CLEAN_FILES "output.map;${EXECUTABLE_OUTPUT_PATH}/${PROJECT_NAME}.bin;${EXECUTABLE_OUTPUT_PATH}/${PROJECT_NAME}.hex")

