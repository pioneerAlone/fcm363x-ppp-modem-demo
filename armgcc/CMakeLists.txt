# CROSS COMPILER SETTING
set(CMAKE_SYSTEM_NAME Generic)
cmake_minimum_required(VERSION 3.10.0)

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

project(quec_ppp_modem)

enable_language(ASM)

set(MCUX_BUILD_TYPES flash_release flash_debug)

set(MCUX_SDK_PROJECT_NAME quec_ppp_modem.elf)

if (NOT DEFINED SdkRootDirPath)
    SET(SdkRootDirPath ${ProjDirPath}/../../../../..)
endif()

include(${ProjDirPath}/flags.cmake)
include(${ProjDirPath}/config.cmake)

# Main source files
add_executable(${MCUX_SDK_PROJECT_NAME}
"${ProjDirPath}/../main.c"
"${ProjDirPath}/../hardware_init.c"
"${ProjDirPath}/../pin_mux.c"
"${ProjDirPath}/../pin_mux.h"
"${ProjDirPath}/../board.h"
"${ProjDirPath}/../board.c"
"${ProjDirPath}/../clock_config.h"
"${ProjDirPath}/../clock_config.c"
)

# Config files
target_sources(${MCUX_SDK_PROJECT_NAME} PRIVATE
"${ProjDirPath}/../config/FreeRTOSConfig.h"
"${ProjDirPath}/../config/lwipopts.h"
"${ProjDirPath}/../config/usb_host_config.h"
"${ProjDirPath}/../config/mcux_config.h"
"${ProjDirPath}/../config/app_config.h"
"${ProjDirPath}/../config/quectel_conf.h"
"${ProjDirPath}/../config/fsl_debug_console_conf.h"
)

# USB Host module
target_sources(${MCUX_SDK_PROJECT_NAME} PRIVATE
"${ProjDirPath}/../usb_host/usb_host_handler.c"
"${ProjDirPath}/../usb_host/usb_host_handler.h"
"${ProjDirPath}/../usb_host/usb_host_vendorspecific.c"
"${ProjDirPath}/../usb_host/usb_host_vendorspecific.h"
)

# Modem module
target_sources(${MCUX_SDK_PROJECT_NAME} PRIVATE
"${ProjDirPath}/../modem/modem_manager.c"
"${ProjDirPath}/../modem/modem_manager.h"
"${ProjDirPath}/../modem/modem_at.c"
"${ProjDirPath}/../modem/modem_at.h"
"${ProjDirPath}/../modem/modem_ppp.c"
"${ProjDirPath}/../modem/modem_ppp.h"
"${ProjDirPath}/../modem/network_tests.c"
"${ProjDirPath}/../modem/network_tests.h"
"${ProjDirPath}/../modem/modem_db.c"
"${ProjDirPath}/../modem/modem_db.h"
"${ProjDirPath}/../modem/modem_auto_detect.c"
"${ProjDirPath}/../modem/modem_auto_detect.h"
"${ProjDirPath}/../modem/log_manager.c"
"${ProjDirPath}/../modem/log_manager.h"
)

# Include directories
target_include_directories(${MCUX_SDK_PROJECT_NAME} PRIVATE
    ${ProjDirPath}/..
    ${ProjDirPath}/../config
    ${ProjDirPath}/../usb_host
    ${ProjDirPath}/../modem
)

set_source_files_properties("${ProjDirPath}/../config/FreeRTOSConfig.h" PROPERTIES COMPONENT_CONFIG_FILE "middleware_freertos-kernel_config")
set_source_files_properties("${ProjDirPath}/../config/usb_host_config.h" PROPERTIES COMPONENT_CONFIG_FILE "middleware_usb_host_ehci_config_header")

if(CMAKE_BUILD_TYPE STREQUAL flash_release)
     target_compile_definitions(${MCUX_SDK_PROJECT_NAME}  PRIVATE $<$<COMPILE_LANGUAGE:ASM>:>)
endif()

if(CMAKE_BUILD_TYPE STREQUAL flash_debug)
     target_compile_definitions(${MCUX_SDK_PROJECT_NAME}  PRIVATE $<$<COMPILE_LANGUAGE:ASM>:>)
endif()

if(CMAKE_BUILD_TYPE STREQUAL flash_release)
     target_compile_definitions(${MCUX_SDK_PROJECT_NAME}  PRIVATE $<$<COMPILE_LANGUAGE:C>:>)
endif()

if(CMAKE_BUILD_TYPE STREQUAL flash_debug)
     target_compile_definitions(${MCUX_SDK_PROJECT_NAME}  PRIVATE $<$<COMPILE_LANGUAGE:C>:>)
endif()

if(CMAKE_BUILD_TYPE STREQUAL flash_release)
     target_compile_definitions(${MCUX_SDK_PROJECT_NAME}  PRIVATE $<$<COMPILE_LANGUAGE:CXX>:>)
endif()

if(CMAKE_BUILD_TYPE STREQUAL flash_debug)
     target_compile_definitions(${MCUX_SDK_PROJECT_NAME}  PRIVATE $<$<COMPILE_LANGUAGE:CXX>:>)
endif()

include(${SdkRootDirPath}/devices/RW612/all_lib_device.cmake)

IF(NOT DEFINED TARGET_LINK_SYSTEM_LIBRARIES)
    SET(TARGET_LINK_SYSTEM_LIBRARIES "-lm -lc -lgcc -lnosys")
ENDIF()

TARGET_LINK_LIBRARIES(${MCUX_SDK_PROJECT_NAME} PRIVATE -Wl,--start-group)

target_link_libraries(${MCUX_SDK_PROJECT_NAME} PRIVATE ${TARGET_LINK_SYSTEM_LIBRARIES})

TARGET_LINK_LIBRARIES(${MCUX_SDK_PROJECT_NAME} PRIVATE -Wl,--end-group)

ADD_CUSTOM_COMMAND(TARGET ${MCUX_SDK_PROJECT_NAME} POST_BUILD COMMAND ${CMAKE_OBJCOPY}
-Obinary ${EXECUTABLE_OUTPUT_PATH}/${MCUX_SDK_PROJECT_NAME} ${EXECUTABLE_OUTPUT_PATH}/quec_ppp_modem.bin)

set_target_properties(${MCUX_SDK_PROJECT_NAME} PROPERTIES ADDITIONAL_CLEAN_FILES "output.map;${EXECUTABLE_OUTPUT_PATH}/quec_ppp_modem.bin")

# wrap all libraries with -Wl,--start-group -Wl,--end-group to prevent link order issue
group_link_libraries()