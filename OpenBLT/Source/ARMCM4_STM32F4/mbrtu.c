#include "boot.h"
#if (BOOT_COM_MBRTU_ENABLE > 0)
#include "stm32f4xx.h"

#define MBRTU_BYTE_TX_TIMEOUT_MS (10U)

#if (BOOT_COM_MBRTU_CHANNEL_INDEX == 0)
#define MBRTU_USART_INSTANCE USART1
#define MBRTU_USART_IRQn     USART1_IRQn
#elif (BOOT_COM_MBRTU_CHANNEL_INDEX == 1)
#define MBRTU_USART_INSTANCE USART2
#define MBRTU_USART_IRQn     USART2_IRQn
#elif (BOOT_COM_MBRTU_CHANNEL_INDEX == 2)
#define MBRTU_USART_INSTANCE USART3
#define MBRTU_USART_IRQn     USART3_IRQn
#else
#error "Unsupported BOOT_COM_MBRTU_CHANNEL_INDEX"
#endif

static UART_HandleTypeDef mbrtuUartHandle;
static blt_int16u mbRtuT3_5Ticks = 0U;

static blt_bool MbRtuReceiveByte(blt_int8u *data);
static void     MbRtuTransmitByte(blt_int8u data, blt_bool end_of_packet);

void MbRtuInit(void)
{
    blt_int16u startTimeTicks;
    blt_int16u deltaTimeTicks;
    blt_int16u currentTimeTicks;
    blt_int8u  rxDummy = 0U;

    ASSERT_CT((BOOT_COM_MBRTU_CHANNEL_INDEX == 0) ||
              (BOOT_COM_MBRTU_CHANNEL_INDEX == 1) ||
              (BOOT_COM_MBRTU_CHANNEL_INDEX == 2));

    if (BOOT_COM_MBRTU_BAUDRATE > 19200)
    {
        mbRtuT3_5Ticks = 175U; /* 1750 us at 100 kHz (10 us per tick) */
    }
    else
    {
        mbRtuT3_5Ticks = (blt_int16u)(((3850000UL + (BOOT_COM_MBRTU_BAUDRATE - 1U)) /
                                       BOOT_COM_MBRTU_BAUDRATE) + 1U);
    }

    mbrtuUartHandle.Instance = MBRTU_USART_INSTANCE;
    mbrtuUartHandle.Init.BaudRate = BOOT_COM_MBRTU_BAUDRATE;
#if (BOOT_COM_MBRTU_STOPBITS == 1)
    mbrtuUartHandle.Init.StopBits = UART_STOPBITS_1;
#else
    mbrtuUartHandle.Init.StopBits = UART_STOPBITS_2;
#endif
#if (BOOT_COM_MBRTU_PARITY == 0)
    mbrtuUartHandle.Init.Parity     = UART_PARITY_NONE;
    mbrtuUartHandle.Init.WordLength = UART_WORDLENGTH_8B;
#elif (BOOT_COM_MBRTU_PARITY == 1)
    mbrtuUartHandle.Init.Parity     = UART_PARITY_ODD;
    mbrtuUartHandle.Init.WordLength = UART_WORDLENGTH_9B;
#else
    mbrtuUartHandle.Init.Parity     = UART_PARITY_EVEN;
    mbrtuUartHandle.Init.WordLength = UART_WORDLENGTH_9B;
#endif
    mbrtuUartHandle.Init.Mode         = UART_MODE_TX_RX;
    mbrtuUartHandle.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    mbrtuUartHandle.Init.OverSampling = UART_OVERSAMPLING_16;
    (void)HAL_UART_Init(&mbrtuUartHandle);

    /* Polling mode only: ensure NVIC UART IRQ remains disabled. */
    HAL_NVIC_DisableIRQ(MBRTU_USART_IRQn);
    HAL_NVIC_ClearPendingIRQ(MBRTU_USART_IRQn);

    MbRtuDriverOutputControlHook(BLT_FALSE);

    startTimeTicks = MbRtuFreeRunningCounterGet();
    do
    {
        CopService();
        currentTimeTicks = MbRtuFreeRunningCounterGet();
        if (MbRtuReceiveByte(&rxDummy) == BLT_TRUE)
        {
            startTimeTicks = currentTimeTicks;
        }
        deltaTimeTicks = (blt_int16u)(currentTimeTicks - startTimeTicks);
    }
    while (deltaTimeTicks < mbRtuT3_5Ticks);
}

void MbRtuTransmitPacket(blt_int8u *data, blt_int8u len)
{
    static blt_int8u txPacket[BOOT_COM_MBRTU_TX_MAX_DATA + 5U];
    blt_int16u checksum;

    ASSERT_RT(len <= BOOT_COM_MBRTU_TX_MAX_DATA);

    txPacket[0] = BOOT_COM_MBRTU_NODE_ID;
    txPacket[1] = BOOT_COM_MBRTU_FCT_CODE_USER_XCP;
    txPacket[2] = len;
    CpuMemCopy((blt_addr)&txPacket[3], (blt_addr)data, len);
    checksum = MbRtuCrcCalculate(&txPacket[0], (blt_int16u)(len + 3U));
    txPacket[len + 3U] = (blt_int8u)(checksum & 0xFFU);
    txPacket[len + 4U] = (blt_int8u)(checksum >> 8U);

    MbRtuDelay(BOOT_COM_MBRTU_DRIVER_OUTPUT_ENABLE_DELAY_US);
    MbRtuDriverOutputControlHook(BLT_TRUE);
    MbRtuDelay(BOOT_COM_MBRTU_DRIVER_OUTPUT_ENABLE_DELAY_US);

    for (blt_int16u idx = 0U; idx < (blt_int16u)(len + 5U); idx++)
    {
        CopService();
        blt_bool eop = (idx == (blt_int16u)(len + 4U)) ? BLT_TRUE : BLT_FALSE;
        MbRtuTransmitByte(txPacket[idx], eop);
    }

    MbRtuDelay(BOOT_COM_MBRTU_DRIVER_OUTPUT_DISABLE_DELAY_US);
    MbRtuDriverOutputControlHook(BLT_FALSE);
    MbRtuDelay(BOOT_COM_MBRTU_DRIVER_OUTPUT_DISABLE_DELAY_US);
}

blt_bool MbRtuReceivePacket(blt_int8u *data, blt_int8u *len)
{
    static blt_int8u  rxPacket[BOOT_COM_MBRTU_RX_MAX_DATA + 5U];
    static blt_int8u  rxLength = 0U;
    static blt_bool   packetRxInProgress = BLT_FALSE;
    static blt_int16u lastRxByteTimeTicks = 0U;
    blt_int8u rxByte = 0U;
    blt_int16u currentTimeTicks = MbRtuFreeRunningCounterGet();

    if (MbRtuReceiveByte(&rxByte) == BLT_TRUE)
    {
        lastRxByteTimeTicks = currentTimeTicks;
        if (packetRxInProgress == BLT_FALSE)
        {
            rxLength = 0U;
            packetRxInProgress = BLT_TRUE;
        }
        if (rxLength < (blt_int8u)sizeof(rxPacket))
        {
            rxPacket[rxLength++] = rxByte;
        }
        else
        {
            packetRxInProgress = BLT_FALSE;
        }
    }

    if (packetRxInProgress == BLT_TRUE)
    {
        blt_int16u delta = (blt_int16u)(currentTimeTicks - lastRxByteTimeTicks);
        if (delta >= mbRtuT3_5Ticks)
        {
            packetRxInProgress = BLT_FALSE;
            if (rxLength >= 5U)
            {
                blt_int16u crcCalc = MbRtuCrcCalculate(&rxPacket[0], (blt_int16u)(rxLength - 2U));
                blt_int16u crcRx   = (blt_int16u)rxPacket[rxLength - 2U] |
                                     ((blt_int16u)rxPacket[rxLength - 1U] << 8U);
                if ((crcCalc == crcRx) &&
                    (rxPacket[0] == BOOT_COM_MBRTU_NODE_ID) &&
                    (rxPacket[1] == BOOT_COM_MBRTU_FCT_CODE_USER_XCP) &&
                    (rxPacket[2] == (blt_int8u)(rxLength - 5U)))
                {
                    CpuMemCopy((blt_addr)data, (blt_addr)&rxPacket[3], (blt_int16u)(rxLength - 5U));
                    *len = (blt_int8u)(rxLength - 5U);
                    return BLT_TRUE;
                }
            }
        }
    }
    return BLT_FALSE;
}

static blt_bool MbRtuReceiveByte(blt_int8u *data)
{
    if (__HAL_UART_GET_FLAG(&mbrtuUartHandle, UART_FLAG_ORE) != RESET)
    {
        __HAL_UART_CLEAR_OREFLAG(&mbrtuUartHandle);
    }
    if (__HAL_UART_GET_FLAG(&mbrtuUartHandle, UART_FLAG_RXNE) != RESET)
    {
        blt_bool err = (__HAL_UART_GET_FLAG(&mbrtuUartHandle, UART_FLAG_FE) != RESET)
                           ? BLT_TRUE : BLT_FALSE;
#if (BOOT_COM_MBRTU_PARITY > 0)
        if (__HAL_UART_GET_FLAG(&mbrtuUartHandle, UART_FLAG_PE) != RESET)
        {
            err = BLT_TRUE;
        }
#endif
        blt_int8u val = (blt_int8u)(mbrtuUartHandle.Instance->DR & 0xFFU);
        if (err == BLT_FALSE)
        {
            *data = val;
            return BLT_TRUE;
        }
    }
    return BLT_FALSE;
}

static void MbRtuTransmitByte(blt_int8u data, blt_bool end_of_packet)
{
    blt_int32u start_ms = TimerGet();

    /* Ensure TXE is ready (and SR read precedes DR write to clear TC). */
    while (__HAL_UART_GET_FLAG(&mbrtuUartHandle, UART_FLAG_TXE) == RESET)
    {
        CopService();
        if ((blt_int32u)(TimerGet() - start_ms) >= MBRTU_BYTE_TX_TIMEOUT_MS)
        {
            break;
        }
    }

    mbrtuUartHandle.Instance->DR = data;
    start_ms = TimerGet();

    if (end_of_packet == BLT_FALSE)
    {
        while (__HAL_UART_GET_FLAG(&mbrtuUartHandle, UART_FLAG_TXE) == RESET)
        {
            CopService();
            if ((blt_int32u)(TimerGet() - start_ms) >= MBRTU_BYTE_TX_TIMEOUT_MS)
            {
                break;
            }
        }
    }
    else
    {
        while (__HAL_UART_GET_FLAG(&mbrtuUartHandle, UART_FLAG_TC) == RESET)
        {
            CopService();
            if ((blt_int32u)(TimerGet() - start_ms) >= MBRTU_BYTE_TX_TIMEOUT_MS)
            {
                break;
            }
        }
    }
}

blt_int16u MbRtuFreeRunningCounterGet(void)
{
    /* Shared 100 kHz (10 us) TIM1 counter initialized by TimerInit(). */
    return (blt_int16u)TIM1->CNT;
}
#endif /* BOOT_COM_MBRTU_ENABLE > 0 */
