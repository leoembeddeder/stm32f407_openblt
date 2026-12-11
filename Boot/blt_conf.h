#ifndef BLT_CONF_H
#define BLT_CONF_H

/* ── CPU Driver Configuration ───────────────────────────────────────────────── */
#define BOOT_CPU_XTAL_SPEED_KHZ           (8000)
#define BOOT_CPU_SYSTEM_SPEED_KHZ         (96000)
#define BOOT_CPU_BYTE_ORDER_MOTOROLA      (0)
#define BOOT_CPU_USER_PROGRAM_START_HOOK  (1)

/* ── Communication Interfaces (ALL 4 XCP Transports Enabled) ────────────────── */
/* 1. XCP on CAN (CAN1: PA11 RX, PA12 TX @ 500 kbps) */
#define BOOT_COM_CAN_ENABLE               (1)
#define BOOT_COM_CAN_BAUDRATE             (500000)
#define BOOT_COM_CAN_TX_MSG_ID            (0x7E1)
#define BOOT_COM_CAN_RX_MSG_ID            (0x667)
#define BOOT_COM_CAN_CHANNEL_INDEX        (0)

/* 2. XCP on RS232 (USART1: PA9 TX, PA10 RX @ 57600 8N1) */
#define BOOT_COM_RS232_ENABLE             (1)
#define BOOT_COM_RS232_BAUDRATE           (57600)
#define BOOT_COM_RS232_CHANNEL_INDEX      (0)

/* 3. XCP on Modbus RTU over RS485 (USART2: PA2 TX, PA3 RX, PG6 DE/RE @ 57600 8E1) */
#define BOOT_COM_MBRTU_ENABLE             (1)
#define BOOT_COM_MBRTU_BAUDRATE           (57600)
#define BOOT_COM_MBRTU_STOPBITS           (1)
#define BOOT_COM_MBRTU_PARITY             (2) /* 0=None, 1=Odd, 2=Even */
#define BOOT_COM_MBRTU_CHANNEL_INDEX      (1) /* USART2 */
#define BOOT_COM_MBRTU_NODE_ID            (1)

/* 4. XCP on USB (USB_OTG_HS internal FS PHY: PB14 DM, PB15 DP) */
#define BOOT_COM_USB_ENABLE               (1)

/* ── Backdoor & Non-Volatile Memory Configuration ───────────────────────────── */
#define BOOT_BACKDOOR_HOOKS_ENABLE        (0)
#define BOOT_NVM_HOOKS_ENABLE             (0)
#define BOOT_NVM_SIZE_KB                  (1024) /* STM32F407ZGT6 = 1024 KB Flash */
#define BOOT_NVM_CHECKSUM_HOOKS_ENABLE    (0)

/* ── Flash Layout & Checksum Configuration ──────────────────────────────────── */
#define BOOT_FLASH_CUSTOM_LAYOUT_ENABLE   (1)
/* STM32F407xx has 98 vectors (0x188 bytes); checksum lives right at 0x188. */
#define BOOT_FLASH_VECTOR_TABLE_CS_OFFSET (0x188)

/* ── Watchdog / LED Status & Optional Modules ───────────────────────────────── */
#define BOOT_COP_HOOKS_ENABLE             (1)
#define BOOT_EVENTS_ENABLE                (0)
#define BOOT_XCP_SEED_KEY_ENABLE          (0)

#endif /* BLT_CONF_H */
