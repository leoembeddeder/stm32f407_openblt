#include "boot.h"
#if (BOOT_COM_USB_ENABLE > 0)
#include "usb.h"
#include "tusb.h"
#include "stm32f4xx.h"

#ifndef BOOT_COM_USB_BACKDOOR_EXTENSION_MS
#define BOOT_COM_USB_BACKDOOR_EXTENSION_MS (2000)
#endif

#if (CFG_TUSB_POLLING_ENABLED <= 0)
#error "CFG_TUSB_POLLING_ENABLED must be > 0"
#endif

#if (BOARD_TUD_RHPORT == 1)
#define BLT_USB_OTG_INST USB_OTG_HS
#define BLT_USB_OTG_IRQn OTG_HS_IRQn
#else
#define BLT_USB_OTG_INST USB_OTG_FS
#define BLT_USB_OTG_IRQn OTG_FS_IRQn
#endif

static PCD_HandleTypeDef usbHandle;

static blt_bool UsbReceiveByte(blt_int8u *data);

void UsbInit(void)
{
    usbHandle.Instance = BLT_USB_OTG_INST;
    HAL_PCD_MspInit(&usbHandle);
    /* Polling mode only: TinyUSB calls tud_int_handler() from UsbReceivePacket(). */
    HAL_NVIC_DisableIRQ(BLT_USB_OTG_IRQn);
    HAL_NVIC_ClearPendingIRQ(BLT_USB_OTG_IRQn);

    /* Bypass VBUS sensing before TinyUSB initializes the embedded FS PHY. */
    BLT_USB_OTG_INST->GCCFG |= USB_OTG_GCCFG_NOVBUSSENS;
    BLT_USB_OTG_INST->GCCFG &= ~(USB_OTG_GCCFG_VBUSBSEN | USB_OTG_GCCFG_VBUSASEN);

    tud_init(BOARD_TUD_RHPORT);

#if (BOOT_BACKDOOR_HOOKS_ENABLE == 0)
    if (BackDoorGetExtension() < BOOT_COM_USB_BACKDOOR_EXTENSION_MS)
    {
        BackDoorSetExtension(BOOT_COM_USB_BACKDOOR_EXTENSION_MS);
    }
#endif
}

void UsbFree(void)
{
    tud_disconnect();
    usbHandle.Instance = BLT_USB_OTG_INST;
    HAL_PCD_MspDeInit(&usbHandle);
}

void UsbTransmitPacket(blt_int8u *data, blt_int8u len)
{
    blt_int32u result;

    ASSERT_RT(len <= BOOT_COM_USB_TX_MAX_DATA);
    result = tud_vendor_write(&len, 1U);
    ASSERT_RT(result == 1U);
    result = tud_vendor_write(data, len);
    ASSERT_RT(result == len);
    tud_vendor_flush();
}

blt_bool UsbReceivePacket(blt_int8u *data, blt_int8u *len)
{
    static blt_int8u xcpCtoReqPacket[BOOT_COM_USB_RX_MAX_DATA + 1U];
    static blt_int8u xcpCtoRxLength = 0U;
    static blt_bool  xcpCtoRxInProgress = BLT_FALSE;

    tud_int_handler(BOARD_TUD_RHPORT);
    tud_task();

    if (xcpCtoRxInProgress == BLT_FALSE)
    {
        if (UsbReceiveByte(&xcpCtoReqPacket[0]) == BLT_TRUE)
        {
            if ((xcpCtoReqPacket[0] > 0U) && (xcpCtoReqPacket[0] <= BOOT_COM_USB_RX_MAX_DATA))
            {
                xcpCtoRxInProgress = BLT_TRUE;
                xcpCtoRxLength = 0U;
            }
        }
    }
    else
    {
        if (UsbReceiveByte(&xcpCtoReqPacket[xcpCtoRxLength + 1U]) == BLT_TRUE)
        {
            xcpCtoRxLength++;
            if (xcpCtoRxLength == xcpCtoReqPacket[0])
            {
                CpuMemCopy((blt_addr)data, (blt_addr)&xcpCtoReqPacket[1], xcpCtoRxLength);
                xcpCtoRxInProgress = BLT_FALSE;
                *len = xcpCtoRxLength;
                return BLT_TRUE;
            }
        }
    }
    return BLT_FALSE;
}

static blt_bool UsbReceiveByte(blt_int8u *data)
{
    if (tud_vendor_available())
    {
        if (tud_vendor_read(data, 1U) == 1U)
        {
            return BLT_TRUE;
        }
    }
    return BLT_FALSE;
}

void tud_mount_cb(void)
{
    UsbConnectHook(BLT_TRUE);
}

void tud_umount_cb(void)
{
    UsbConnectHook(BLT_FALSE);
}

void tud_suspend_cb(bool remote_wakeup_en)
{
    (void)remote_wakeup_en;
    UsbEnterLowPowerModeHook();
}

void tud_resume_cb(void)
{
    UsbLeaveLowPowerModeHook();
}
#endif /* BOOT_COM_USB_ENABLE > 0 */
