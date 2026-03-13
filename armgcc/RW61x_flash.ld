/*
** ###################################################################
**     Processors:          RW612ETA1I
**                          RW612HNA1I
**                          RW612UKA1I
**
**     Compiler:            GNU C Compiler
**     Reference manual:    RW61X User manual Rev. 0.95, June 2022
**     Version:             rev. 1.0, 2021-03-16
**     Build:               b220521
**
**     Abstract:
**         Linker file for the GNU C Compiler
**
**     Copyright 2016 Freescale Semiconductor, Inc.
**     Copyright 2016-2022 NXP
**
**     SPDX-License-Identifier: BSD-3-Clause
**
**     http:                 www.nxp.com
**     mail:                 support@nxp.com
**
** ###################################################################
*/

/* Entry Point */
ENTRY(Reset_Handler)

m_flash_start                       = 0x08000000;
m_flash_size                        = 0x800000;
m_flash_end                         = m_flash_start + m_flash_size - 1;
m_flash_sector_size                 = 0x1000;

m_boot_flash_conf_sector_start      = m_flash_start;
m_boot_flash_conf_offset            = 0x400;
m_boot_flash_conf_start             = m_boot_flash_conf_sector_start + m_boot_flash_conf_offset;
m_boot_flash_conf_sector_end        = m_boot_flash_conf_sector_start + m_flash_sector_size - 1;

wifi_fw_size                        = 0xA0000;
ble_fw_size                         = 0x50000;
z154_fw_size                        = 0x50000;
fw_storage_start                    = 0x08400000;
fw_storage_size                     = (wifi_fw_size + ble_fw_size + z154_fw_size) * 2;
fw_storage_end                      = fw_storage_start + fw_storage_size -1;

PROVIDE(fw_cpu1 = fw_wifi_act_start);
PROVIDE(fw_cpu2_ble = fw_ble_act_start);
PROVIDE(fw_cpu2_combo = fw_15d5_act_start);

m_app_start                         = m_boot_flash_conf_sector_end + 1;
m_app_stated_size                   = (fw_storage_start - m_app_start - m_flash_sector_size);
m_app_end                           = m_app_start + m_app_stated_size - 1;

m_interrupts_start                  = m_app_start;
m_interrupts_size                   = 0x280;
m_text_start                        = m_interrupts_start + m_interrupts_size;
m_text_size                         = m_app_stated_size - m_interrupts_size + fw_storage_size;
m_text_end                          = m_text_start + m_text_size - 1;

FW_UPDATE_STORAGE_START             = m_app_end + 1;
FW_UPDATE_STORAGE_SIZE              = m_app_stated_size;
FW_UPDATE_STORAGE_OFFSET            = FW_UPDATE_STORAGE_START - m_flash_start;
FW_ACTIVE_APP_START                 = m_app_start;
FW_ACTIVE_APP_OFFSET                = m_app_start  - m_flash_start;
FW_ACTIVE_APP_SIZE                  = m_app_stated_size;

__FACTORY_DATA_START                = fw_storage_end + 1;
__FACTORY_DATA_START_OFFSET         = __FACTORY_DATA_START - m_flash_start;
__FACTORY_DATA_SIZE                 = DEFINED(gUseFactoryData_d) ? m_flash_sector_size : 0;
__FACTORY_DATA_END                  = __FACTORY_DATA_START + __FACTORY_DATA_SIZE - 1;

PROD_DATA_BASE_ADDR                 = __FACTORY_DATA_END + 1;
PROD_DATA_SIZE                      = m_flash_sector_size;
PROD_DATA_END                       = PROD_DATA_BASE_ADDR + m_flash_sector_size - 1;

NV_STORAGE_START_ADDRESS            = PROD_DATA_END + 1;
NV_STORAGE_START_ADDRESS_OFFSET     = NV_STORAGE_START_ADDRESS - m_flash_start;
NV_STORAGE_MAX_SECTORS              = DEFINED(gNVMSectorCountLink_d) ? gNVMSectorCountLink_d : 16;
NV_STORAGE_SECTOR_SIZE              = m_flash_sector_size;
NV_STORAGE_SIZE                     = NV_STORAGE_MAX_SECTORS * NV_STORAGE_SECTOR_SIZE;
NV_STORAGE_END_ADDRESS              = NV_STORAGE_START_ADDRESS + NV_STORAGE_SIZE - 1;

__heap_size__        = 0x1000;
__stack_size__       = 0x1000;
HEAP_SIZE  = DEFINED(__heap_size__)  ? __heap_size__  : 0x1000;
STACK_SIZE = DEFINED(__stack_size__) ? __stack_size__ : 0x1000;
M_VECTOR_RAM_SIZE = DEFINED(__ram_vector_table__) ? 0x00000280 : 0;

/* Specify the memory areas */
MEMORY
{
  m_flash_config        (RX)  : ORIGIN = 0x08000000, LENGTH = 0x00001000
  m_interrupts          (RX)  : ORIGIN = 0x08001000, LENGTH = 0x00000280
  m_text                (RX)  : ORIGIN = m_text_start, LENGTH = m_text_size
  m_factory_data        (RX)  : ORIGIN = __FACTORY_DATA_START, LENGTH = __FACTORY_DATA_SIZE
  m_data                (RW)  : ORIGIN = 0x20000000, LENGTH = 0x00123000
}

/* Define output sections */
SECTIONS
{
  .flash_config :
  {
    . = ALIGN(4);
    FILL(0xFF)
    . = 0x400;
    __FLASH_BASE = .;
    KEEP(* (.flash_conf))     /* flash config section */
    . = 0x1000;
  } > m_flash_config

  /* The startup code goes first into internal ram */
  .interrupts :
  {
    . = ALIGN(4);
    __VECTOR_TABLE = .;
    __Vectors = .;
    KEEP(*(.isr_vector))     /* Startup code */
    FILL(0x00)
    . = 0x280;
  } > m_interrupts

  /* The program code and other data goes into internal ram */
  .text :
  {
    . = ALIGN(4);
    *(.text* .rodata*)
    *(.glue_7)               /* glue arm to thumb code */
    *(.glue_7t)              /* glue thumb to arm code */
    *(.eh_frame)
    KEEP (*(.init))
    KEEP (*(.fini))
    . = ALIGN(4);
  } > m_text

  .ARM.extab :
  {
    *(.ARM.extab* .gnu.linkonce.armextab.*)
  } > m_text

  .ARM :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } > m_text

 .ctors :
  {
    __CTOR_LIST__ = .;
    KEEP (*crtbegin.o(.ctors))
    KEEP (*crtbegin?.o(.ctors))
    KEEP (*(EXCLUDE_FILE(*crtend?.o *crtend.o) .ctors))
    KEEP (*(SORT(.ctors.*)))
    KEEP (*(.ctors))
    __CTOR_END__ = .;
  } > m_text

  .dtors :
  {
    __DTOR_LIST__ = .;
    KEEP (*crtbegin.o(.dtors))
    KEEP (*crtbegin?.o(.dtors))
    KEEP (*(EXCLUDE_FILE(*crtend?.o *crtend.o) .dtors))
    KEEP (*(SORT(.dtors.*)))
    KEEP (*(.dtors))
    __DTOR_END__ = .;
  } > m_text

  .preinit_array :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } > m_text

  .init_array :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } > m_text

  .fini_array :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } > m_text

  __etext = .;
  __DATA_ROM = .;

  .interrupts_ram :
  {
    . = ALIGN(4);
    __VECTOR_RAM__ = .;
    __interrupts_ram_start__ = .;
    *(.m_interrupts_ram)
    . += M_VECTOR_RAM_SIZE;
    . = ALIGN(4);
    __interrupts_ram_end__ = .;
  } > m_data

  __VECTOR_RAM = DEFINED(__ram_vector_table__) ? __VECTOR_RAM__ : ORIGIN(m_interrupts);
  __RAM_VECTOR_TABLE_SIZE_BYTES = DEFINED(__ram_vector_table__) ? (__interrupts_ram_end__ - __interrupts_ram_start__) : 0x0;

  .data : AT(__DATA_ROM)
  {
    . = ALIGN(4);
    __DATA_RAM = .;
    __data_start__ = .;
    *(CodeQuickAccess)
    *(DataQuickAccess)
    *(m_usb_dma_init_data)
    *(.data)
    *(.data*)
    KEEP(*(.jcr*))
    . = ALIGN(4);
    __data_end__ = .;
  } > m_data

  __DATA_END = __DATA_ROM + (__data_end__ - __data_start__);
  _image_size = __DATA_END - __VECTOR_TABLE;

  /* Uninitialized data section */
  .bss :
  {
    . = ALIGN(4);
    __START_BSS = .;
    __bss_start__ = .;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    __bss_end__ = .;
    __END_BSS = .;
  } > m_data

  .heap :
  {
    . = ALIGN(8);
    __end__ = .;
    PROVIDE(end = .);
    __HeapBase = .;
    . += HEAP_SIZE;
    __HeapLimit = .;
    __heap_limit = .;
  } > m_data

  .stack :
  {
    . = ALIGN(8);
    . += STACK_SIZE;
  } > m_data

  /* Initializes stack on the end of block */
  __StackTop   = ORIGIN(m_data) + LENGTH(m_data);
  __StackLimit = __StackTop - STACK_SIZE;
  PROVIDE(__stack = __StackTop);

  .ARM.attributes 0 : { *(.ARM.attributes) }

  ASSERT(__StackLimit >= __HeapLimit, "region m_data overflowed with stack and heap")

/* RAM configuration */
__ram_vector_table__ = 1;

__ram_vector_table_size__         =  DEFINED(__ram_vector_table__) ? 0x00000280 : 0;
__ram_vector_table_offset__       =  DEFINED(__ram_vector_table__) ? 0x0000027F : 0;

m_interrupts_ram_start            = 0x20000000;
m_interrupts_ram_end              = 0x20000000 + __ram_vector_table_offset__;

m_data_start                      = m_interrupts_ram_start + __ram_vector_table_size__;
m_data_end                        = 0x2012FFFF;

__HEAP_end__             = m_data_end - __stack_size__;
}
