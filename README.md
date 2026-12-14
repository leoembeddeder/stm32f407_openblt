# OpenBLT Port for STM32F407ZGT6 (STM32 HAL + Keil MDK-ARM)

Port of [Feaser OpenBLT](https://github.com/feaser/openblt) to the **STM32F407ZGT6** board (`HSE = 8 MHz`, `SYSCLK = 96 MHz`, `APB1 = 24 MHz`, `APB2 = 48 MHz`, `USB = 48 MHz`) using pure **STM32Cube HAL** drivers across all four XCP interfaces:

- **XCP on CAN (`CAN1`)**: `PA11` (RX) / `PA12` (TX), `500 kbps` (`TX = 0x7E1`, `RX = 0x667`)
- **XCP on RS232 (`USART1`)**: `PA9` (TX) / `PA10` (RX), `57600 8N1`
- **XCP on Modbus RTU / RS485 (`USART2`)**: `PA2` (TX) / `PA3` (RX) + `PG6` (`485_RE`), `57600 8E1`, Node ID `1`
- **XCP on USB (`USB_OTG_HS` Internal FS PHY)**: `PB14` (`DM`) / `PB15` (`DP`), TinyUSB polling + WinUSB BOS

---

## Flash Partition Map (`STM32F407ZGT6` — 1024 KB)

| Region | Flash Sectors | Address Range | Size | Target |
| :--- | :--- | :--- | :--- | :--- |
| **OpenBLT Bootloader** | Sectors `0..3` | `0x08000000 .. 0x0800FFFF` | `64 KB` | `openblt_boot` |
| **User Application (`Prog`)** | Sectors `4..11` | `0x08010000 .. 0x080FFFFF` | `960 KB` | `openblt_prog` |

Vector table checksum (`BOOT_FLASH_VECTOR_TABLE_CS_OFFSET`) is located at offset `0x188` (`0x08010188`, 98 vectors x 4 B) matching `Prog/MDK-ARM/startup_stm32f407xx_prog.s`.

---

## LED Status Indicators

| Pin | Function | Behavior |
| :--- | :--- | :--- |
| **`PE3`** (`LED0_STAT`) | Bootloader heartbeat | Blinks every `100 ms` while `openblt_boot` is active |
| **`PE4`** (`LED1_CAN1`) | User program heartbeat | Blinks every `500 ms` while `openblt_prog` is running |

---

## Building & Flashing in Keil MDK-ARM

`Boot` and `Prog` are separated into **two independent Keil MDK-ARM Arm Compiler 6 (`AC6`) projects** (so Keil never cross-compiles bootloader and application sources together):

- **Bootloader project:** `Boot/MDK-ARM/openblt_boot.uvprojx`
- **User Application project:** `Prog/MDK-ARM/openblt_prog.uvprojx`
- **Optional Multi-Project Workspace (opens both):** `stm32f407_openblt.uvmpw`

1. Open `Boot/MDK-ARM/openblt_boot.uvprojx` (or `stm32f407_openblt.uvmpw`), build (`F7`), and flash **`openblt_boot`** to `0x08000000` via ST-Link / J-Link.
2. Open `Prog/MDK-ARM/openblt_prog.uvprojx` and build (`F7`). The post-build `fromelf --m32` step outputs `Prog/MDK-ARM/openblt_prog/openblt_prog.srec`.
3. Open **`MicroBoot.exe`** -> click **Settings**:
   - **XCP on CAN (PCAN)**: `500000 bps`, `TX ID = 0x667` (host->target), `RX ID = 0x7E1` (target->host), Extended `OFF`
   - **XCP on RS232**: `USART1` COM port, `57600 bps`
   - **XCP on Modbus RTU**: `USART2` RS485 COM port, `57600 bps`, `8E1`, Node ID `1`
   - **XCP on USB**: OpenBLT USB (`PB14`/`PB15`)
4. Select `Prog/MDK-ARM/openblt_prog/openblt_prog.srec` in **MicroBoot** to perform an OTA firmware upgrade:
   - `openblt_prog` supports live XCP `CONNECT` reactivation while running on **CAN1**, **USART1 RS232**, and **USART2 Modbus RTU**.
   - For **USB-only** sessions, reset the board while **MicroBoot** is trying to connect so the bootloader catches the request during the 2.5 s startup backdoor window.
