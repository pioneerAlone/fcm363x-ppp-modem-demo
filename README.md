# FCM363X + EG800AK PPP Modem Demo 实现规划

---

## 实施进度状态 (更新: 2026-03-06)

### 阶段完成情况

| 阶段 | 状态 | 完成度 | 说明 |
|------|------|--------|------|
| Stage 1: USB Host Vendor驱动 | ✅ 已完成 | 100% | 设备枚举、热插拔支持 |
| Stage 2: AT命令通道 | ✅ 已完成 | 100% | AT接口初始化、命令收发、测试通过 |
| Stage 3: PPP拨号连接 | 🔄 进行中 | 0% | PPP协议集成 |
| Stage 4: LwIP网络集成 | ⏳ 待开始 | 0% | TCP/IP协议栈 |
| Stage 5: 网络应用示例 | ⏳ 待开始 | 0% | TCP/UDP/HTTP |
| Stage 6: 完善与测试 | ⏳ 待开始 | 0% | 稳定性、重连机制 |

### Stage 1 完成详情

- [x] USB Host EHCI 初始化
- [x] Vendor Specific 类驱动框架
- [x] EG800AK 设备识别 (VID=0x2C7C, PID=0x6002)
- [x] Interface 识别 (AT=3, PPP=4)
- [x] 端点配置和管道打开
- [x] 热插拔支持 (断开/重连正常工作)
- [x] 热插拔重启问题修复

### 当前项目结构

```
ppp_modem_demo/
├── main.c                    # 主入口，简洁调用
├── hardware_init.c           # 硬件初始化
├── config/
│   ├── app_config.h          # 应用配置
│   └── FreeRTOSConfig.h      # FreeRTOS 配置
├── modem/
│   ├── modem_manager.c/h     # Modem 状态管理 ✅
│   ├── modem_at.c/h          # AT 命令模块 (框架待完善)
│   └── modem_ppp.c/h         # PPP 拨号模块 (框架待完善)
├── usb_host/
│   ├── usb_host_handler.c/h  # USB Host 任务管理 ✅
│   ├── usb_host_vendorspecific.c/h  # Vendor Specific 驱动 ✅
│   └── usb_host_config.h     # USB 配置 ✅
└── armgcc/                   # CMake 构建系统 ✅
```

### EG800AK USB 端点信息 (已验证)

| Interface | 名称 | Bulk IN | Bulk OUT | Interrupt IN |
|-----------|------|---------|----------|--------------|
| 3 | AT Interface | 0x86 | 0x0F | 0x89 |
| 4 | Modem Interface | 0x81 | 0x0A | 0x88 |

### Stage 2 完成详情

- [x] AT 接口初始化 (Interface 3)
- [x] AT 命令发送/接收 (USB Bulk 传输)
- [x] 响应解析 (OK/ERROR/CME ERROR)
- [x] 基本AT命令实现
  - `AT` - 通信测试 ✅
  - `ATI` - 模块信息 ✅
  - `AT+CPIN?` - SIM卡状态 ✅
  - `AT+CSQ` - 信号强度 ✅
  - `AT+CEREG?` - LTE网络注册 ✅
- [x] 自动测试套件 (5项测试全部通过)

### Stage 3 计划

1. **LwIP PPP 集成**
   - 配置 lwipopts.h 启用 PPP
   - 创建 ppp_pcb 实例
   - 实现 PPP output 回调

2. **PPP over USB 数据通道**
   - 实现 PPP 数据发送 (USB Bulk OUT)
   - 实现 PPP 数据接收 (USB Bulk IN → pppos_input)
   - 处理 PPP 状态回调

3. **PPP 连接流程**
   - ATD*99# 拨号 → CONNECT
   - 启动 PPP 协商
   - 获取 IP 地址
   - 网络就绪

---

## 项目概述

本项目旨在实现FCM363X开发板通过USB Host连接EG800AK LTE模组，建立PPP拨号连接，实现4G网络通信功能。

---

## 一、SDK组件状态分析

### 1.1 已有组件

| 组件 | 状态 | 路径 |
|------|------|------|
| LwIP PPP/PPPOS | ✅ 完整支持 | `middleware/lwip/src/netif/ppp/` |
| USB Host框架 | ✅ 完整支持 | `middleware/usb/host/` |
| USB Host CDC类驱动 | ✅ 完整支持 | `middleware/usb/host/class/usb_host_cdc.c` |
| FreeRTOS | ✅ 完整支持 | `rtos/freertos/` |
| PPP示例代码 | ✅ 存在 | `middleware/lwip/contrib/examples/ppp/pppos_example.c` |

### 1.2 EG800AK USB描述符信息

根据 `Quectel_ECx00x&EG800AK&EG800K&EG810M&EG91xN&EG915K&EG950A_Series_USB_Descriptor_Introduction_V1.4.pdf`:

| 参数 | 值 |
|------|-----|
| VID | 0x2C7C (Quectel) |
| PID | 0x6002 (EG800AK) |
| USB版本 | 2.0 |

**USB接口列表：**

| 接口号 | 名称 | 功能 | 类别 | 关键端点 |
|--------|------|------|------|----------|
| 0 | ECM Interface | ECM配置管理 | CDC-ACM (0x02/0x06) | Int IN: 0x87 |
| 1 | ECM Interface | ECM数据通信 | CDC-Data (0x0A) | Bulk IN: 0x83, OUT: 0x0C |
| 2 | DM Interface | 诊断端口 | Vendor Specific (0xFF) | Bulk IN: 0x82, OUT: 0x0B |
| **3** | **AT Interface** | **AT命令传输** | Vendor Specific (0xFF) | Bulk IN: 0x86, OUT: 0x0F |
| **4** | **Modem Interface** | **PPP连接** | Vendor Specific (0xFF) | Bulk IN: 0x81, OUT: 0x0A |
| 5 | NMEA Interface | NMEA信息 | Vendor Specific (0xFF) | Bulk IN: 0x85, OUT: 0x04 |

### 1.3 需要开发的组件

| 组件 | 说明 |
|------|------|
| USB Host Vendor驱动 | 识别EG800AK，枚举Interface 3/4 |
| AT命令管理器 | 通过Interface 3发送AT命令控制Modem |
| PPP over USB适配器 | 通过Interface 4传输PPP数据帧 |

---

## 二、工程配置方法

### 2.1 工程目录结构

```
boards/fcm363x/quectel_examples/ppp_modem_demo/
├── armgcc/
│   ├── CMakeLists.txt
│   ├── config.cmake
│   ├── flags.cmake
│   ├── build_all.bat
│   ├── build_all.sh
│   ├── clean.bat
│   └── clean.sh
├── source/
│   ├── main.c                    # 主程序入口
│   ├── hardware_init.c           # 硬件初始化
│   ├── pin_mux.c                 # 引脚配置
│   ├── pin_mux.h
│   ├── usb_host_quectel.c        # USB Host Vendor驱动
│   ├── usb_host_quectel.h
│   ├── quec_at_manager.c         # AT命令管理
│   ├── quec_at_manager.h
│   ├── quec_ppp_usb.c            # PPP over USB适配器
│   └── quec_ppp_usb.h
├── board/
│   ├── board.c
│   ├── board.h
│   ├── clock_config.c
│   └── clock_config.h
├── config/
│   ├── FreeRTOSConfig.h
│   ├── lwipopts.h                # LwIP配置(启用PPP)
│   ├── usb_host_config.h         # USB Host配置
│   ├── mcux_config.h
│   └── fsl_debug_console_conf.h
├── doc/
│   └── readme.md
└── ppp_modem_demo.xml            # 工程描述文件(MCUXpresso识别)
```

### 2.2 修改 RW612_manifest_v3_15.xml

在manifest文件的`<board id="fcm363x">`节点下的`<examples>`中添加：

```xml
<!-- 在 RW612_manifest_v3_15.xml 中添加 -->
<example id="fcm363x_quec_ppp_modem_demo" 
         name="quec_ppp_modem" 
         brief="This PPP Modem demo demonstrates 4G LTE connectivity using EG800AK module over USB. Features include USB Host enumeration for Quectel modem, AT command management, PPP dial-up connection, and LwIP network stack integration for TCP/IP communication." 
         toolchain="armgcc" 
         compiler="compiler_gcc" 
         category="quectel_examples" 
         path="boards/fcm363x/quectel_examples/ppp_modem_demo">
  <external path="boards/fcm363x/quectel_examples/ppp_modem_demo" type="xml">
    <files mask="ppp_modem_demo.xml"/>
  </external>
</example>
```

### 2.3 创建 ppp_modem_demo.xml

创建工程描述文件，供MCUXpresso for VSCode识别：

```xml
<?xml version="1.0" encoding="UTF-8"?>
<ksdk:examples xmlns:ksdk="http://nxp.com/ksdk/2.0/ksdk_manifest_v3.0.xsd" 
               xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" 
               xsi:schemaLocation="http://nxp.com/ksdk/2.0/ksdk_manifest_v3.0.xsd manifest.xsd">
  <externalDefinitions>
    <!-- 核心定义 -->
    <definition extID="cm33_RW612"/>
    <definition extID="device.RW612_CMSIS.RW612"/>
    <definition extID="device.RW612_system.RW612"/>
    <definition extID="device.RW612_startup.RW612"/>
    <definition extID="CMSIS_Include_core_cm.RW612"/>
    
    <!-- 平台驱动 -->
    <definition extID="platform.drivers.common.RW612"/>
    <definition extID="platform.drivers.clock.RW612"/>
    <definition extID="platform.drivers.power.RW612"/>
    <definition extID="platform.drivers.reset.RW612"/>
    <definition extID="platform.drivers.lpc_gpio.RW612"/>
    <definition extID="platform.drivers.flexcomm.RW612"/>
    <definition extID="platform.drivers.flexcomm_usart.RW612"/>
    <definition extID="platform.drivers.flexspi.RW612"/>
    <definition extID="platform.drivers.cache_cache64.RW612"/>
    
    <!-- USB Host -->
    <definition extID="middleware.usb.common_header.RW612"/>
    <definition extID="middleware.usb.host.common_header.RW612"/>
    <definition extID="middleware.usb.host_controller_ehci.RW612"/>
    <definition extID="middleware.usb.host.stack.RW612"/>
    <definition extID="middleware.usb.host_cdc.RW612"/>
    
    <!-- FreeRTOS -->
    <definition extID="middleware.freertos-kernel.RW612"/>
    <definition extID="middleware.freertos-kernel.heap_4.RW612"/>
    <definition extID="middleware.freertos-kernel.cm33_non_trustzone.RW612"/>
    <definition extID="middleware.freertos-kernel.config.RW612"/>
    <definition extID="component.osa_free_rtos.RW612"/>
    
    <!-- LwIP -->
    <definition extID="middleware.lwip.RW612"/>
    <definition extID="middleware.lwip.sys_arch.dynamic.RW612"/>
    
    <!-- 组件 -->
    <definition extID="utility.debug_console.RW612"/>
    <definition extID="component.serial_manager.RW612"/>
    <definition extID="component.serial_manager_uart.RW612"/>
    <definition extID="component.usart_adapter.RW612"/>
    <definition extID="component.lists.RW612"/>
    <definition extID="platform.utilities.assert.RW612"/>
    
    <!-- 工具链 -->
    <definition extID="armgcc"/>
  </externalDefinitions>
  
  <example id="fcm363x_quec_ppp_modem_demo" 
           name="quec_ppp_modem" 
           device_core="cm33_RW612" 
           dependency="device.RW612_CMSIS.RW612 device.RW612_system.RW612 device.RW612_startup.RW612 CMSIS_Include_core_cm.RW612 platform.drivers.common.RW612 platform.drivers.clock.RW612 platform.drivers.power.RW612 platform.drivers.reset.RW612 platform.drivers.lpc_gpio.RW612 platform.drivers.flexcomm.RW612 platform.drivers.flexcomm_usart.RW612 platform.drivers.flexspi.RW612 platform.drivers.cache_cache64.RW612 middleware.usb.common_header.RW612 middleware.usb.host.common_header.RW612 middleware.usb.host_controller_ehci.RW612 middleware.usb.host.stack.RW612 middleware.usb.host_cdc.RW612 middleware.freertos-kernel.RW612 middleware.freertos-kernel.heap_4.RW612 middleware.freertos-kernel.cm33_non_trustzone.RW612 middleware.freertos-kernel.config.RW612 component.osa_free_rtos.RW612 middleware.lwip.RW612 middleware.lwip.sys_arch.dynamic.RW612 utility.debug_console.RW612 component.serial_manager.RW612 component.serial_manager_uart.RW612 component.usart_adapter.RW612 component.lists.RW612 platform.utilities.assert.RW612 armgcc">
    <projects>
      <project type="com.crt.advproject.projecttype.exe" nature="org.eclipse.cdt.core.cnature"/>
    </projects>
    
    <memory>
      <memoryBlock id="QSPI_FLASH_RW612" name="QSPI_FLASH" addr="08000000" size="00800000" type="ExtFlash" access="RO"/>
      <memoryBlock id="SRAM_RW612" name="SRAM" addr="20000000" size="00130000" type="RAM" access="RW"/>
    </memory>
    
    <toolchainSettings>
      <toolchainSetting id_refs="armgcc">
        <option id="gnu.c.compiler.option.preprocessor.def.symbols" type="stringList">
          <value>MCUXPRESSO_SDK</value>
          <value>CPU_RW612ETA2I</value>
          <value>RW612_SERIES</value>
          <value>SDK_DEBUGCONSOLE=1</value>
          <value>SDK_DEBUGCONSOLE_UART=1</value>
          <value>USE_RTOS=1</value>
          <value>SDK_OS_FREE_RTOS</value>
          <value>FSL_OSA_TASK_ENABLE=1</value>
          <value>PRINTF_ADVANCED_ENABLE=1</value>
          <value>PRINTF_FLOAT_ENABLE=1</value>
          <value>SERIAL_PORT_TYPE_UART=1</value>
          <value>USB_HOST_CONFIG_EHCI=1</value>
          <value>USB_HOST_CONFIG_MAX_POWER=250</value>
          <!-- LwIP PPP配置 -->
          <value>PPP_SUPPORT=1</value>
          <value>PPPOS_SUPPORT=1</value>
          <value>PPP_IPV4_SUPPORT=1</value>
          <value>PAP_SUPPORT=1</value>
          <value>CHAP_SUPPORT=1</value>
        </option>
        <option id="gnu.c.link.option.nostdlibs" type="boolean">
          <value>true</value>
        </option>
        <option id="com.crt.advproject.link.fpu" type="enum">
          <value>com.crt.advproject.link.fpu.fpv5sp.hard</value>
        </option>
        <option id="com.crt.advproject.gcc.fpu" type="enum">
          <value>com.crt.advproject.gcc.fpu.fpv5sp.hard</value>
        </option>
        <option id="gnu.c.compiler.option.misc.other" type="string">
          <value>-c -ffunction-sections -fdata-sections -fno-builtin -mcpu=cortex-m33+nodsp -fomit-frame-pointer</value>
        </option>
      </toolchainSetting>
    </toolchainSettings>
    
    <!-- 源文件定义 -->
    <source path="armgcc" project_relative_path="./" type="workspace" toolchain="armgcc">
      <files mask="CMakeLists.txt"/>
      <files mask="config.cmake"/>
      <files mask="flags.cmake"/>
      <files mask="build_all.bat"/>
      <files mask="build_all.sh"/>
    </source>
    
    <source path="source" project_relative_path="source" type="src">
      <files mask="main.c"/>
      <files mask="hardware_init.c"/>
      <files mask="pin_mux.c"/>
      <files mask="usb_host_quectel.c"/>
      <files mask="quec_at_manager.c"/>
      <files mask="quec_ppp_usb.c"/>
    </source>
    
    <source path="source" project_relative_path="source" type="c_include">
      <files mask="pin_mux.h"/>
      <files mask="usb_host_quectel.h"/>
      <files mask="quec_at_manager.h"/>
      <files mask="quec_ppp_usb.h"/>
    </source>
    
    <source path="board" project_relative_path="board" type="src">
      <files mask="board.c"/>
      <files mask="clock_config.c"/>
    </source>
    
    <source path="board" project_relative_path="board" type="c_include">
      <files mask="board.h"/>
      <files mask="clock_config.h"/>
    </source>
    
    <source path="config" project_relative_path="config" type="c_include">
      <files mask="FreeRTOSConfig.h"/>
      <files mask="lwipopts.h"/>
      <files mask="usb_host_config.h"/>
      <files mask="mcux_config.h"/>
      <files mask="fsl_debug_console_conf.h"/>
    </source>
    
    <source path="doc" project_relative_path="doc" type="doc">
      <files mask="readme.md"/>
    </source>
    
    <include_paths>
      <include_path path="source" project_relative_path="source" type="c_include"/>
      <include_path path="board" project_relative_path="board" type="c_include"/>
      <include_path path="config" project_relative_path="config" type="c_include"/>
    </include_paths>
  </example>
</ksdk:examples>
```

---

## 三、代码架构设计

### 3.1 整体架构

```
┌─────────────────────────────────────────────────────────────────────────┐
│                          Application Layer                               │
│                    (MQTT Client / HTTP Client / Socket)                  │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                            LwIP Stack                                    │
│                     (TCP/IP / UDP / DNS / DHCP)                         │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                          PPP/PPPOS Layer                                 │
│              middleware/lwip/src/netif/ppp/ (SDK已有)                    │
│                                                                          │
│   关键API:                                                               │
│   - pppos_create(netif, output_cb, link_status_cb, ctx)                 │
│   - ppp_connect(ppp, 0)                                                  │
│   - pppos_input(ppp, data, len)                                         │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│              PPP over USB Adapter (quec_ppp_usb.c)                       │
│                                                                          │
│   - quec_ppp_output_cb(): PPP数据 → USB Bulk OUT                        │
│   - quec_ppp_rx_task(): USB Bulk IN → pppos_input()                     │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                  USB Host Vendor Driver (usb_host_quectel.c)             │
│                                                                          │
│   - 识别EG800AK (VID=0x2C7C, PID=0x6002)                                │
│   - 枚举Interface 3 (AT) 和 Interface 4 (Modem/PPP)                     │
│   - 打开Bulk IN/OUT管道                                                  │
└─────────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                    USB Host Framework (SDK已有)                          │
│              middleware/usb/host/usb_host_framework.c                    │
└─────────────────────────────────────────────────────────────────────────┘
```

### 3.2 连接流程

```
┌──────────────────────────────────────────────────────────────┐
│  Step 1: 枚举EG800AK设备 (VID=0x2C7C, PID=0x6002)            │
└──────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌──────────────────────────────────────────────────────────────┐
│  Step 2: 打开 Interface 3 (AT Interface)                     │
│          Bulk IN: 0x86, Bulk OUT: 0x0F                       │
│          发送AT命令初始化Modem:                               │
│          AT+CPIN?                    (检查SIM卡)             │
│          AT+CREG?                    (检查网络注册)          │
│          AT+CGDCONT=1,"IP","apn"    (配置PDP上下文)          │
│          ATD*99#                     (拨号建立PPP连接)       │
└──────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌──────────────────────────────────────────────────────────────┐
│  Step 3: 等待 CONNECT 响应                                   │
│          Modem已进入PPP模式                                  │
└──────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌──────────────────────────────────────────────────────────────┐
│  Step 4: 切换到 Interface 4 (Modem Interface)                │
│          Bulk IN: 0x81, Bulk OUT: 0x0A                       │
└──────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌──────────────────────────────────────────────────────────────┐
│  Step 5: 启动LwIP PPP                                        │
│          pppos_create() → ppp_connect()                      │
│          通过Bulk端点收发PPP数据帧                            │
└──────────────────────────────────────────────────────────────┘
```

---

## 四、模块详细设计

### 4.1 USB Host Vendor驱动 (usb_host_quectel.h)

```c
#ifndef __USB_HOST_QUECTEL_H__
#define __USB_HOST_QUECTEL_H__

#include "usb_host.h"

/* EG800AK USB识别 */
#define QUECTEL_VID                 0x2C7C
#define EG800AK_PID                 0x6002

/* EG800AK 接口号 */
#define EG800AK_IFACE_AT            3       /* AT命令接口 */
#define EG800AK_IFACE_MODEM         4       /* PPP Modem接口 */

/* 端点地址 */
#define EG800AK_AT_BULK_IN          0x86
#define EG800AK_AT_BULK_OUT         0x0F
#define EG800AK_MODEM_BULK_IN       0x81
#define EG800AK_MODEM_BULK_OUT      0x0A
#define EG800AK_MODEM_INT_IN        0x88

typedef struct _quectel_instance_struct {
    usb_device_handle deviceHandle;
    usb_host_interface_handle atInterfaceHandle;
    usb_host_interface_handle modemInterfaceHandle;
    usb_host_pipe_handle atInPipe;
    usb_host_pipe_handle atOutPipe;
    usb_host_pipe_handle modemInPipe;
    usb_host_pipe_handle modemOutPipe;
    usb_host_pipe_handle modemIntPipe;
    uint16_t atInMaxPacketSize;
    uint16_t atOutMaxPacketSize;
    uint16_t modemInMaxPacketSize;
    uint16_t modemOutMaxPacketSize;
    uint8_t deviceState;
} quectel_instance_struct_t;

/* API函数声明 */
usb_status_t USB_HostQuectelInit(usb_device_handle deviceHandle, 
                                  usb_host_class_handle *classHandle);
usb_status_t USB_HostQuectelDeinit(usb_device_handle deviceHandle, 
                                    usb_host_class_handle classHandle);

usb_status_t USB_HostQuectelAtSend(usb_host_class_handle classHandle,
                                    uint8_t *buffer, uint32_t bufferLength,
                                    transfer_callback_t callbackFn, void *callbackParam);
usb_status_t USB_HostQuectelAtRecv(usb_host_class_handle classHandle,
                                    uint8_t *buffer, uint32_t bufferLength,
                                    transfer_callback_t callbackFn, void *callbackParam);

usb_status_t USB_HostQuectelModemSend(usb_host_class_handle classHandle,
                                       uint8_t *buffer, uint32_t bufferLength,
                                       transfer_callback_t callbackFn, void *callbackParam);
usb_status_t USB_HostQuectelModemRecv(usb_host_class_handle classHandle,
                                       uint8_t *buffer, uint32_t bufferLength,
                                       transfer_callback_t callbackFn, void *callbackParam);

usb_status_t USB_HostQuectelEvent(usb_device_handle deviceHandle,
                                   usb_host_configuration_handle configurationHandle,
                                   uint32_t eventCode);

#endif /* __USB_HOST_QUECTEL_H__ */
```

### 4.2 AT命令管理器 (quec_at_manager.h)

```c
#ifndef __QUEC_AT_MANAGER_H__
#define __QUEC_AT_MANAGER_H__

#include <stdint.h>
#include "FreeRTOS.h"
#include "semphr.h"
#include "usb_host_quectel.h"

typedef enum {
    AT_STATE_IDLE = 0,
    AT_STATE_WAITING_RESPONSE,
    AT_STATE_PPP_MODE
} at_state_t;

typedef struct {
    char response[512];
    uint16_t length;
    int8_t error;       /* 0=OK, -1=ERROR, -2=TIMEOUT */
} at_response_t;

typedef struct {
    quectel_instance_struct_t *quectelInst;
    at_state_t state;
    SemaphoreHandle_t atMutex;
    SemaphoreHandle_t respSemaphore;
    char *expectedResponse;
    uint32_t timeout;
    uint8_t rxBuffer[256];
    uint16_t rxLen;
} at_manager_t;

/* 初始化 */
int QUEC_AT_Init(at_manager_t *atMgr, quectel_instance_struct_t *quectelInst);

/* 发送AT命令 (阻塞) */
int QUEC_AT_SendCmd(at_manager_t *atMgr, const char *cmd, 
                    char *response, uint16_t respSize, uint32_t timeout_ms);

/* 常用AT命令封装 */
int QUEC_AT_SetPDPContext(at_manager_t *atMgr, int cid, const char *apn);
int QUEC_AT_DialPPP(at_manager_t *atMgr);          /* ATD*99# */
int QUEC_AT_CheckSIM(at_manager_t *atMgr);          /* AT+CPIN? */
int QUEC_AT_GetSignal(at_manager_t *atMgr, int *rssi);
int QUEC_AT_GetNetworkReg(at_manager_t *atMgr, int *stat);

/* USB接收回调处理 */
void QUEC_AT_RxCallback(at_manager_t *atMgr, uint8_t *data, uint32_t len);

#endif /* __QUEC_AT_MANAGER_H__ */
```

### 4.3 PPP over USB适配器 (quec_ppp_usb.h)

```c
#ifndef __QUEC_PPP_USB_H__
#define __QUEC_PPP_USB_H__

#include "lwip/netif.h"
#include "netif/ppp/ppp.h"
#include "usb_host_quectel.h"
#include "quec_at_manager.h"

typedef enum {
    PPP_USB_STATE_IDLE = 0,
    PPP_USB_STATE_INIT_USB,
    PPP_USB_STATE_INIT_MODEM,
    PPP_USB_STATE_DIALING,
    PPP_USB_STATE_CONNECTING,
    PPP_USB_STATE_CONNECTED,
    PPP_USB_STATE_DISCONNECTED,
    PPP_USB_STATE_ERROR
} ppp_usb_state_t;

typedef struct {
    /* USB相关 */
    quectel_instance_struct_t *quectelInst;
    at_manager_t *atMgr;
    
    /* PPP相关 */
    ppp_pcb *ppp;
    struct netif ppp_netif;
    
    /* 状态 */
    ppp_usb_state_t state;
    
    /* 配置 */
    char apn[64];
    char username[32];
    char password[32];
    
    /* 缓冲区 */
    uint8_t rx_buffer[512];
    
    /* 任务相关 */
    TaskHandle_t pppTaskHandle;
    SemaphoreHandle_t stateMutex;
    
    /* 回调 */
    void (*linkStatusCb)(ppp_usb_state_t state, struct netif *netif);
} ppp_usb_t;

/* API函数 */
int QUEC_PPP_Init(ppp_usb_t *pppCtx, 
                  quectel_instance_struct_t *quectelInst,
                  const char *apn, const char *username, const char *password);
int QUEC_PPP_Connect(ppp_usb_t *pppCtx);
int QUEC_PPP_Disconnect(ppp_usb_t *pppCtx);
void QUEC_PPP_RegisterCallback(ppp_usb_t *pppCtx, 
                               void (*callback)(ppp_usb_state_t state, struct netif *netif));
ppp_usb_state_t QUEC_PPP_GetState(ppp_usb_t *pppCtx);

/* USB回调 */
void QUEC_PPP_UsbRxCallback(ppp_usb_t *pppCtx, uint8_t *data, uint32_t len);

#endif /* __QUEC_PPP_USB_H__ */
```

---

## 五、LwIP配置

### 5.1 lwipopts.h 关键配置

```c
/* 基础配置 */
#define NO_SYS                          0
#define LWIP_SOCKET                     1
#define LWIP_NETCONN                    1

/* 内存配置 */
#define MEM_ALIGNMENT                   4
#define MEM_SIZE                        (32*1024)
#define MEMP_NUM_PBUF                   32
#define MEMP_NUM_UDP_PCB                6
#define MEMP_NUM_TCP_PCB                10
#define MEMP_NUM_TCP_PCB_LISTEN         8
#define MEMP_NUM_TCP_SEG                16
#define MEMP_NUM_NETBUF                 8
#define MEMP_NUM_NETCONN                8

/* PBUF配置 */
#define PBUF_POOL_SIZE                  16
#define PBUF_POOL_BUFSIZE               512

/* TCP配置 */
#define LWIP_TCP                        1
#define TCP_MSS                         536
#define TCP_SND_BUF                     (4*TCP_MSS)
#define TCP_WND                         (4*TCP_MSS)
#define TCP_RECVMBOX_SIZE               8

/* UDP配置 */
#define LWIP_UDP                        1
#define UDP_RECVMBOX_SIZE               8

/* DNS配置 */
#define LWIP_DNS                        1
#define DNS_TABLE_SIZE                  4
#define DNS_MAX_NAME_LENGTH             128

/* DHCP配置 */
#define LWIP_DHCP                       1

/* IGMP配置 */
#define LWIP_IGMP                       1

/* ========== PPP配置 ========== */
#define PPP_SUPPORT                     1
#define PPPOS_SUPPORT                   1

/* PPP IPv4支持 */
#define PPP_IPV4_SUPPORT                1

/* PPP IPv6支持 (可选) */
#define PPP_IPV6_SUPPORT                0

/* 认证支持 */
#define PAP_SUPPORT                     1
#define CHAP_SUPPORT                    1
#define MSCHAP_SUPPORT                  0
#define EAP_SUPPORT                     0

/* PPP内存池 */
#define MEMP_NUM_PPP_PCB                1
#define MEMP_NUM_PPPOS_INTERFACES       1

/* PPP调试 */
#define PPP_DEBUG                       LWIP_DBG_ON

/* VJ压缩 */
#define VJ_SUPPORT                      1

/* CCP/MPPE (可选，用于加密) */
#define CCP_SUPPORT                     0
#define MPPE_SUPPORT                    0
```

---

## 六、开发步骤

### 阶段一：USB Host Vendor驱动开发 (2-3天)

1. **创建工程框架**
   - 创建工程目录结构
   - 编写 ppp_modem_demo.xml
   - 更新 RW612_manifest_v3_15.xml

2. **实现USB枚举**
   - 实现 `USB_HostQuectelEvent()` 处理设备插入/拔出
   - 识别VID/PID
   - 枚举Interface 3和Interface 4
   - 打开Bulk管道

3. **测试USB枚举**
   - 编译并下载
   - 连接EG800AK
   - 验证设备识别和管道打开

### 阶段二：AT命令管理器开发 (1-2天)

1. **实现AT命令发送**
   - 实现 `QUEC_AT_SendCmd()` 阻塞式AT命令
   - 实现响应解析（OK/ERROR）

2. **实现常用AT命令封装**
   - `QUEC_AT_CheckSIM()` - SIM卡检测
   - `QUEC_AT_GetNetworkReg()` - 网络注册状态
   - `QUEC_AT_SetPDPContext()` - PDP上下文配置
   - `QUEC_AT_DialPPP()` - PPP拨号

3. **测试AT命令**
   - 验证SIM卡识别
   - 验证网络注册
   - 验证拨号成功（收到CONNECT）

### 阶段三：PPP over USB适配器开发 (2-3天)

1. **集成LwIP PPP**
   - 实现 `ppp_output_cb()` 输出回调
   - 实现 `ppp_link_status_cb()` 状态回调
   - 创建PPP任务

2. **实现数据收发**
   - USB Bulk IN → `pppos_input()`
   - `ppp_output_cb()` → USB Bulk OUT

3. **实现状态机**
   - IDLE → INIT_MODEM → DIALING → CONNECTING → CONNECTED
   - 断线重连机制

4. **测试PPP连接**
   - 验证PPP握手成功
   - 验证获取IP地址
   - Ping测试

### 阶段四：应用层开发 (1-2天)

1. **实现网络应用示例**
   - TCP客户端示例
   - HTTP客户端示例
   - MQTT客户端示例（可选）

2. **优化和稳定性测试**
   - 长时间运行测试
   - 断线重连测试
   - 网络切换测试

---

## 七、参考资料

### 7.1 SDK内部参考

| 资源 | 路径 |
|------|------|
| LwIP PPP实现 | `middleware/lwip/src/netif/ppp/` |
| PPP示例代码 | `middleware/lwip/contrib/examples/ppp/pppos_example.c` |
| USB Host CDC驱动 | `middleware/usb/host/class/usb_host_cdc.c` |
| USB Host CDC示例 | `boards/fcm363x/usb_examples/usb_host_cdc/` |
| QuecBLE示例 | `boards/fcm363x/quectel_examples/quec_ble/` |

### 7.2 外部参考

| 资源 | 链接 |
|------|------|
| FreeRTOS Cellular Interface | https://github.com/FreeRTOS/FreeRTOS-Cellular-Interface |
| LwIP PPP文档 | https://savannah.nongnu.org/projects/lwip/ |
| EG800AK AT命令手册 | Quectel官网下载 |

---

## 八、注意事项

1. **EG800AK接口是Vendor Specific (0xFF)**，不是标准CDC类，需要自定义USB驱动逻辑

2. **拨号顺序**：
   - 先在AT接口发送 `ATD*99#`
   - 等待 `CONNECT` 响应
   - 切换到Modem接口启动PPP

3. **PPP认证**：如果运营商需要PAP/CHAP认证，需要配置用户名密码

4. **内存配置**：PPP需要较大的内存，注意调整 `MEM_SIZE` 和 `PBUF_POOL_SIZE`

5. **重连机制**：建议实现自动重连逻辑，处理网络异常断开

6. **线程安全**：LwIP PPP API需要在TCPIP线程上下文中调用，或使用 `pppos_input_tcpip()` 进行线程安全的数据输入

---

## 九、预估工作量

| 阶段 | 工作量 | 说明 |
|------|--------|------|
| USB Host Vendor驱动 | 2-3天 | 设备枚举、管道管理 |
| AT命令管理器 | 1-2天 | AT命令收发、响应解析 |
| PPP over USB适配器 | 2-3天 | LwIP PPP集成、数据收发 |
| 测试与优化 | 2-3天 | 连接稳定性、重连机制 |
| **总计** | **7-11天** | |
