#include "boot.h"
#if (BOOT_COM_RS232_ENABLE > 0)
#include "stm32f4xx.h"

#define RS232_CTO_RX_PACKET_TIMEOUT_MS (200U)
#define RS232_BYTE_TX_TIMEOUT_MS       (10U)

#if (BOOT_COM_RS232_CHANNEL_INDEX == 0)
#define RS232_USART_INSTANCE USART1
#define RS232_USART_IRQn     USART1_IRQn
#elif (BOOT_COM_RS232_CHANNEL_INDEX == 1)
#define RS232_USART_INSTANCE USART2
#define RS232_USART_IRQn     USART2_IRQn
#elif (BOOT_COM_RS232_CHANNEL_INDEX == 2)
#define RS232_USART_INSTANCE USART3
#define RS232_USART_IRQn     USART3_IRQn
#else
#error "Unsupported BOOT_COM_RS232_CHANNEL_INDEX"
#endif

static UART_HandleTypeDef rs232UartHandle;

static blt_bool Rs232ReceiveByte(blt_int8u *data);
static void     Rs232TransmitByte(blt_int8u data);

void Rs232Init(void)
{
    ASSERT_CT((BOOT_COM_RS232_CHANNEL_INDEX == 0) ||
              (BOOT_COM_RS232_CHANNEL_INDEX == 1) ||
              (BOOT_COM_RS232_CHANNEL_INDEX == 2));

    rs232UartHandle.Instance          = RS232_USART_INSTANCE;
    rs232UartHandle.Init.BaudRate     = BOOT_COM_RS232_BAUDRATE;
    rs232UartHandle.Init.WordLength   = UART_WORDLENGTH_8B;
    rs232UartHandle.Init.StopBits     = UART_STOPBITS_1;
    rs232UartHandle.Init.Parity       = UART_PARITY_NONE;
    rs232UartHandle.Init.Mode         = UART_MODE_TX_RX;
    rs232UartHandle.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    rs232UartHandle.Init.OverSampling = UART_OVERSAMPLING_16;
    (void)HAL_UART_Init(&rs232UartHandle);

    /* Polling mode only: ensure NVIC UART IRQ remains disabled. */
    HAL_NVIC_DisableIRQ(RS232_USART_IRQn);
    HAL_NVIC_ClearPendingIRQ(RS232_USART_IRQn);
}

void Rs232TransmitPacket(blt_int8u *data, blt_int8u len)
{
#if (BOOT_COM_RS232_CS_TYPE == 1)
    blt_int8u csByte = len;
#endif
    ASSERT_RT(len <= BOOT_COM_RS232_TX_MAX_DATA);

    Rs232TransmitByte(len);
    for (blt_int16u i = 0U; i < len; i++)
    {
        CopService();
        Rs232TransmitByte(data[i]);
#if (BOOT_COM_RS232_CS_TYPE == 1)
        csByte = (blt_int8u)(csByte + data[i]);
#endif
    }
#if (BOOT_COM_RS232_CS_TYPE == 1)
    Rs232TransmitByte(csByte);
#endif
}

blt_bool Rs232ReceivePacket(blt_int8u *data, blt_int8u *len)
{
    static blt_int8u  xcpCtoReqPacket[BOOT_COM_RS232_RX_MAX_DATA + 3U];
    static blt_int8u  xcpCtoRxLength = 0U;
    static blt_bool   xcpCtoRxInProgress = BLT_FALSE;
    static blt_int32u xcpCtoRxStartTime = 0U;
#if (BOOT_COM_RS232_CS_TYPE == 1)
    blt_int8u csLen = 1U;
#else
    blt_int8u csLen = 0U;
#endif

    if (xcpCtoRxInProgress == BLT_FALSE)
    {
        if (Rs232ReceiveByte(&xcpCtoReqPacket[0]) == BLT_TRUE)
        {
            if ((xcpCtoReqPacket[0] > 0U) && (xcpCtoReqPacket[0] <= BOOT_COM_RS232_RX_MAX_DATA))
            {
                xcpCtoRxStartTime = TimerGet();
                xcpCtoRxLength = 0U;
                xcpCtoRxInProgress = BLT_TRUE;
            }
        }
    }
    else
    {
        if (Rs232ReceiveByte(&xcpCtoReqPacket[xcpCtoRxLength + 1U]) == BLT_TRUE)
        {
            xcpCtoRxLength++;
            if (xcpCtoRxLength == (blt_int8u)(xcpCtoReqPacket[0] + csLen))
            {
#if (BOOT_COM_RS232_CS_TYPE == 1)
                blt_int8u csByte = 0U;
                for (blt_int16u idx = 0U; idx < xcpCtoRxLength; idx++)
                {
                    csByte = (blt_int8u)(csByte + xcpCtoReqPacket[idx]);
                }
                if (csByte != xcpCtoReqPacket[xcpCtoRxLength])
                {
                    xcpCtoRxInProgress = BLT_FALSE;
                    return BLT_FALSE;
                }
#endif
                xcpCtoRxLength = (blt_int8u)(xcpCtoRxLength - csLen);
                CpuMemCopy((blt_addr)data, (blt_addr)&xcpCtoReqPacket[1], xcpCtoRxLength);
                xcpCtoRxInProgress = BLT_FALSE;
                *len = xcpCtoRxLength;
                return BLT_TRUE;
            }
        }
        else if ((blt_int32u)(TimerGet() - xcpCtoRxStartTime) >= RS232_CTO_RX_PACKET_TIMEOUT_MS)
        {
            xcpCtoRxInProgress = BLT_FALSE;
        }
    }
    return BLT_FALSE;
}

static blt_bool Rs232ReceiveByte(blt_int8u *data)
{
    if (__HAL_UART_GET_FLAG(&rs232UartHandle, UART_FLAG_ORE) != RESET)
    {
        __HAL_UART_CLEAR_OREFLAG(&rs232UartHandle);
    }
    if (__HAL_UART_GET_FLAG(&rs232UartHandle, UART_FLAG_RXNE) != RESET)
    {
        blt_bool err = ((__HAL_UART_GET_FLAG(&rs232UartHandle, UART_FLAG_FE) != RESET) ||
                        (__HAL_UART_GET_FLAG(&rs232UartHandle, UART_FLAG_NE) != RESET))
                           ? BLT_TRUE : BLT_FALSE;
        blt_int8u val = (blt_int8u)(rs232UartHandle.Instance->DR & 0xFFU);
        if (err == BLT_FALSE)
        {
            *data = val;
            return BLT_TRUE;
        }
    }
    return BLT_FALSE;
}

static void Rs232TransmitByte(blt_int8u data)
{
    (void)HAL_UART_Transmit(&rs232UartHandle, &data, 1U, RS232_BYTE_TX_TIMEOUT_MS);
}
#endif /* BOOT_COM_RS232_ENABLE > 0 */
