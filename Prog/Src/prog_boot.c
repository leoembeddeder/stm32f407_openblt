#include "prog_boot.h"
#include "main.h"

/* Match Boot/blt_conf.h transport parameters */
#define PROG_CAN_RX_MSG_ID      (0x667U)
#define PROG_RS232_BAUDRATE     (57600U)
#define PROG_MBRTU_BAUDRATE     (57600U)
#define PROG_MBRTU_NODE_ID      (1U)
#define PROG_MBRTU_XCP_FCT_CODE (109U)

static CAN_HandleTypeDef  s_can1Handle;
static UART_HandleTypeDef s_usart1Handle;
static UART_HandleTypeDef s_usart2Handle;

static uint16_t prog_mbrtu_crc16(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFFU;
    for (uint16_t i = 0U; i < len; i++)
    {
        crc ^= (uint16_t)data[i];
        for (uint8_t bit = 0U; bit < 8U; bit++)
        {
            if ((crc & 0x0001U) != 0U)
            {
                crc = (uint16_t)((crc >> 1U) ^ 0xA001U);
            }
            else
            {
                crc >>= 1U;
            }
        }
    }
    return crc;
}

static void prog_can_init(void)
{
    CAN_FilterTypeDef filter = {0};
    /* 24 MHz APB1 / (3 * (1 + 13 + 2)) = 500 kbps */
    s_can1Handle.Instance                  = CAN1;
    s_can1Handle.Init.Prescaler            = 3U;
    s_can1Handle.Init.Mode                 = CAN_MODE_NORMAL;
    s_can1Handle.Init.SyncJumpWidth        = CAN_SJW_1TQ;
    s_can1Handle.Init.TimeSeg1             = CAN_BS1_13TQ;
    s_can1Handle.Init.TimeSeg2             = CAN_BS2_2TQ;
    s_can1Handle.Init.TimeTriggeredMode    = DISABLE;
    s_can1Handle.Init.AutoBusOff           = ENABLE;
    s_can1Handle.Init.AutoWakeUp           = DISABLE;
    s_can1Handle.Init.AutoRetransmission   = ENABLE;
    s_can1Handle.Init.ReceiveFifoLocked    = DISABLE;
    s_can1Handle.Init.TransmitFifoPriority = DISABLE;
    (void)HAL_CAN_Init(&s_can1Handle);

    uint32_t id_reg   = PROG_CAN_RX_MSG_ID << CAN_RI0R_STID_Pos;
    uint32_t mask_reg = CAN_RI0R_STID_Msk | CAN_RI0R_IDE | CAN_RI0R_RTR;
    filter.FilterBank           = 0U;
    filter.FilterMode           = CAN_FILTERMODE_IDMASK;
    filter.FilterScale          = CAN_FILTERSCALE_32BIT;
    filter.FilterIdHigh         = (uint16_t)(id_reg >> 16U);
    filter.FilterIdLow          = (uint16_t)(id_reg & 0xFFFFU);
    filter.FilterMaskIdHigh     = (uint16_t)(mask_reg >> 16U);
    filter.FilterMaskIdLow      = (uint16_t)(mask_reg & 0xFFFFU);
    filter.FilterFIFOAssignment = CAN_RX_FIFO0;
    filter.FilterActivation     = ENABLE;
    filter.SlaveStartFilterBank = 14U;
    (void)HAL_CAN_ConfigFilter(&s_can1Handle, &filter);
    (void)HAL_CAN_Start(&s_can1Handle);
}

static void prog_uarts_init(void)
{
    /* USART1: XCP on RS232 (57600 8N1) */
    s_usart1Handle.Instance          = USART1;
    s_usart1Handle.Init.BaudRate     = PROG_RS232_BAUDRATE;
    s_usart1Handle.Init.WordLength   = UART_WORDLENGTH_8B;
    s_usart1Handle.Init.StopBits     = UART_STOPBITS_1;
    s_usart1Handle.Init.Parity       = UART_PARITY_NONE;
    s_usart1Handle.Init.Mode         = UART_MODE_TX_RX;
    s_usart1Handle.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    s_usart1Handle.Init.OverSampling = UART_OVERSAMPLING_16;
    (void)HAL_UART_Init(&s_usart1Handle);
    HAL_NVIC_DisableIRQ(USART1_IRQn);
    HAL_NVIC_ClearPendingIRQ(USART1_IRQn);

    /* USART2 + PG6: XCP on Modbus RTU RS485 (57600 8E1) */
    HAL_GPIO_WritePin(RS485_RE_GPIO_Port, RS485_RE_Pin, GPIO_PIN_RESET);
    s_usart2Handle.Instance          = USART2;
    s_usart2Handle.Init.BaudRate     = PROG_MBRTU_BAUDRATE;
    s_usart2Handle.Init.WordLength   = UART_WORDLENGTH_9B;
    s_usart2Handle.Init.StopBits     = UART_STOPBITS_1;
    s_usart2Handle.Init.Parity       = UART_PARITY_EVEN;
    s_usart2Handle.Init.Mode         = UART_MODE_TX_RX;
    s_usart2Handle.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    s_usart2Handle.Init.OverSampling = UART_OVERSAMPLING_16;
    (void)HAL_UART_Init(&s_usart2Handle);
    HAL_NVIC_DisableIRQ(USART2_IRQn);
    HAL_NVIC_ClearPendingIRQ(USART2_IRQn);
}

static void prog_can_poll_activate(void)
{
    CAN_RxHeaderTypeDef hdr;
    uint8_t data[8];

    if (HAL_CAN_GetRxFifoFillLevel(&s_can1Handle, CAN_RX_FIFO0) > 0U)
    {
        if (HAL_CAN_GetRxMessage(&s_can1Handle, CAN_RX_FIFO0, &hdr, data) == HAL_OK)
        {
            if ((hdr.IDE == CAN_ID_STD) && (hdr.RTR == CAN_RTR_DATA) &&
                (hdr.StdId == PROG_CAN_RX_MSG_ID) &&
                (hdr.DLC == 2U) && (data[0] == 0xFFU))
            {
                ProgBootActivate();
            }
        }
    }
}

static void prog_rs232_poll_activate(void)
{
    static uint8_t  pkt[3];
    static uint8_t  cnt = 0U;
    static uint32_t t0 = 0U;

    if (__HAL_UART_GET_FLAG(&s_usart1Handle, UART_FLAG_ORE) != RESET)
    {
        __HAL_UART_CLEAR_OREFLAG(&s_usart1Handle);
    }
    if (__HAL_UART_GET_FLAG(&s_usart1Handle, UART_FLAG_RXNE) != RESET)
    {
        uint8_t b = (uint8_t)(s_usart1Handle.Instance->DR & 0xFFU);
        if ((cnt == 0U) || ((HAL_GetTick() - t0) > 200U))
        {
            cnt = 0U;
            if (b == 2U)
            {
                pkt[cnt++] = b;
                t0 = HAL_GetTick();
            }
        }
        else
        {
            pkt[cnt++] = b;
            if (cnt == 3U)
            {
                cnt = 0U;
                if (pkt[1] == 0xFFU)
                {
                    ProgBootActivate();
                }
            }
        }
    }
}

static void prog_mbrtu_poll_activate(void)
{
    static uint8_t  pkt[7];
    static uint8_t  cnt = 0U;
    static uint8_t  ignore_until_idle = 0U;
    static uint32_t last_rx = 0U;

    if (__HAL_UART_GET_FLAG(&s_usart2Handle, UART_FLAG_ORE) != RESET)
    {
        __HAL_UART_CLEAR_OREFLAG(&s_usart2Handle);
    }
    if (((cnt > 0U) || (ignore_until_idle != 0U)) && ((HAL_GetTick() - last_rx) >= 4U))
    {
        cnt = 0U;
        ignore_until_idle = 0U;
    }
    if (__HAL_UART_GET_FLAG(&s_usart2Handle, UART_FLAG_RXNE) != RESET)
    {
        uint8_t b = (uint8_t)(s_usart2Handle.Instance->DR & 0xFFU);
        last_rx = HAL_GetTick();
        if (ignore_until_idle != 0U)
        {
            return;
        }
        if (cnt < sizeof(pkt))
        {
            pkt[cnt++] = b;
            if (cnt == sizeof(pkt))
            {
                uint16_t crc_calc = prog_mbrtu_crc16(pkt, 5U);
                uint16_t crc_rx   = (uint16_t)pkt[5] | ((uint16_t)pkt[6] << 8U);
                cnt = 0U;
                if ((crc_calc == crc_rx) &&
                    (pkt[0] == PROG_MBRTU_NODE_ID) &&
                    (pkt[1] == PROG_MBRTU_XCP_FCT_CODE) &&
                    (pkt[2] == 2U) &&
                    (pkt[3] == 0xFFU))
                {
                    ProgBootActivate();
                }
                else
                {
                    ignore_until_idle = 1U;
                }
            }
        }
        else
        {
            cnt = 0U;
            ignore_until_idle = 1U;
        }
    }
}

void ProgBootComInit(void)
{
    prog_can_init();
    prog_uarts_init();
}

void ProgBootComCheckActivationRequest(void)
{
    prog_can_poll_activate();
    prog_rs232_poll_activate();
    prog_mbrtu_poll_activate();
}

void ProgBootActivate(void)
{
    NVIC_SystemReset();
}
