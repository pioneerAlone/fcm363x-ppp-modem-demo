# config to select component, the format is CONFIG_USE_${component}
# Please refer to cmake files below to get available components:
#  ${SdkRootDirPath}/devices/RW612/all_lib_device.cmake

set(CONFIG_COMPILER gcc)
set(CONFIG_TOOLCHAIN armgcc)
set(CONFIG_USE_COMPONENT_CONFIGURATION false)

# Core and device
set(CONFIG_USE_device_CMSIS true)
set(CONFIG_USE_device_system true)
set(CONFIG_USE_device_startup true)
set(CONFIG_USE_CMSIS_Include_core_cm true)

# Platform drivers
set(CONFIG_USE_driver_common true)
set(CONFIG_USE_driver_clock true)
set(CONFIG_USE_driver_power true)
set(CONFIG_USE_driver_reset true)
set(CONFIG_USE_driver_lpc_gpio true)
set(CONFIG_USE_driver_flexcomm true)
set(CONFIG_USE_driver_flexcomm_usart true)
set(CONFIG_USE_driver_flexspi true)
set(CONFIG_USE_driver_cache_cache64 true)
set(CONFIG_USE_driver_flash_config true)
set(CONFIG_USE_driver_i2s_bridge true)
set(CONFIG_USE_driver_inputmux_connections true)
set(CONFIG_USE_driver_io_mux true)
set(CONFIG_USE_driver_iped_rw61x true)
set(CONFIG_USE_driver_memory true)
set(CONFIG_USE_driver_ocotp_rw61x true)

# USB Host
set(CONFIG_USE_middleware_usb_common_header true)
set(CONFIG_USE_middleware_usb_host_common_header true)
set(CONFIG_USE_middleware_usb_host_ehci true)
set(CONFIG_USE_middleware_usb_host_ehci_config_header true)
set(CONFIG_USE_middleware_usb_host_stack true)

# FreeRTOS
set(CONFIG_USE_middleware_freertos-kernel true)
set(CONFIG_USE_middleware_freertos-kernel_heap_4 true)
set(CONFIG_USE_middleware_freertos-kernel_cm33_non_trustzone true)
set(CONFIG_USE_middleware_freertos-kernel_config true)
set(CONFIG_USE_component_osa_free_rtos true)
set(CONFIG_USE_component_osa true)
set(CONFIG_USE_component_osa_template_config true)

# LwIP
set(CONFIG_USE_middleware_lwip true)
set(CONFIG_USE_middleware_lwip_sys_arch_dynamic true)

# Utilities
set(CONFIG_USE_utility_debug_console true)
set(CONFIG_USE_component_serial_manager true)
set(CONFIG_USE_component_serial_manager_uart true)
set(CONFIG_USE_component_usart_adapter true)
set(CONFIG_USE_component_lists true)
set(CONFIG_USE_utility_assert true)
set(CONFIG_USE_utilities_misc_utilities true)
set(CONFIG_USE_utility_str true)
set(CONFIG_USE_component_log true)
set(CONFIG_USE_component_common_task true)

# Flash/Mflash
set(CONFIG_USE_component_mflash_offchip true)
set(CONFIG_USE_component_mflash_file_fcm363x true)

# Quectel components
set(CONFIG_USE_quectel_quec_open_common true)
set(CONFIG_USE_quectel_quec_open_utils true)
set(CONFIG_USE_quectel_quec_open_os true)
set(CONFIG_USE_quectel_quec_open_mem true)

# Configuration
set(CONFIG_CORE cm33)
set(CONFIG_DEVICE RW612)
set(CONFIG_BOARD fcm363x)
set(CONFIG_KIT fcm363x)
set(CONFIG_DEVICE_ID RW612)
set(CONFIG_FPU SP_FPU)
set(CONFIG_DSP NO_DSP)
set(CONFIG_CORE_ID cm33)
set(CONFIG_TRUSTZONE TZ)
