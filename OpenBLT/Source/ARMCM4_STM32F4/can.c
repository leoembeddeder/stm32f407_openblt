#include "boot.h"
#if (BOOT_COM_CAN_ENABLE > 0)
#include "stm32f4xx.h"

#define CAN_MSG_TX_TIMEOUT_MS (50U)

#if (BOOT_COM_CAN_CHANNEL_INDEX == 0)
#define BLT_CAN_INSTANCE CAN1
#elif (BOOT_COM_CAN_CHANNEL_INDEX == 1)
#define BLT_CAN_INSTANCE CAN2
#else
#error "Unsupported BOOT_COM_CAN_CHANNEL_INDEX"
#endif

typedef struct
{
    blt_int8u tseg1;
    blt_int8u tseg2;
} tCanBusTiming;

static const tCanBusTiming canTiming[] =
{
    { 13, 2 }, /* 16 TQ, 87.5% sample point */
    { 11, 4 }, /* 16 TQ, 75.0% sample point */
    {  9, 2 }, /* 12 TQ, 83.3% sample point */
    {  8, 3 }, /* 12 TQ, 75.0% sample point */
    {  6, 1 }, /*  8 TQ, 87.5% sample point */
    {  5, 2 }, /*  8 TQ, 75.0% sample point */
    {  9, 3 }, /* 13 TQ, 76.9% sample point */
    { 14, 5 }, /* 20 TQ, 75.0% sample point */
    { 12, 4 }, /* 17 TQ, 76.5% sample point */
    { 13, 5 }, /* 19 TQ, 73.7% sample point */
    { 15, 5 }, /* 21 TQ, 76.2% sample point */
    { 16, 8 }  /* 25 TQ, 68.0% sample point */
};

static CAN_HandleTypeDef canHandle;

static blt_bool CanGetSpeedConfig(blt_int16u baud_kbps, blt_int16u *prescaler,
                                  blt_int8u *tseg1, blt_int8u *tseg2)
{
    blt_int32u pclk1_khz = HAL_RCC_GetPCLK1Freq() / 1000U;

    for (blt_int8u cnt = 0U; cnt < (sizeof(canTiming) / sizeof(canTiming[0])); cnt++)
    {
        blt_int32u tq = (blt_int32u)canTiming[cnt].tseg1 + (blt_int32u)canTiming[cnt].tseg2 + 1U;
        if ((pclk1_khz % ((blt_int32u)baud_kbps * tq)) == 0U)
        {
            blt_int32u psc = pclk1_khz / ((blt_int32u)baud_kbps * tq);
            if ((psc >= 1U) && (psc <= 1024U))
            {
                *prescaler = (blt_int16u)psc;
                *tseg1 = canTiming[cnt].tseg1;
                *tseg2 = canTiming[cnt].tseg2;
                return BLT_TRUE;
            }
        }
    }
    return BLT_FALSE;
}

void CanInit(void)
{
    blt_int16u prescaler = 0U;
    blt_int8u  tseg1 = 0U;
    blt_int8u  tseg2 = 0U;
    CAN_FilterTypeDef filterConfig = {0};
    blt_int32u rxMsgId = BOOT_COM_CAN_RX_MSG_ID;
    blt_int32u rxFilterId;
    blt_int32u rxFilterMask;

    ASSERT_CT((BOOT_COM_CAN_CHANNEL_INDEX == 0) || (BOOT_COM_CAN_CHANNEL_INDEX == 1));
    if (CanGetSpeedConfig((blt_int16u)(BOOT_COM_CAN_BAUDRATE / 1000U), &prescaler, &tseg1, &tseg2) == BLT_FALSE)
    {
        ASSERT_RT(BLT_FALSE);
    }

    canHandle.Instance = BLT_CAN_INSTANCE;
    canHandle.Init.TimeTriggeredMode    = DISABLE;
    canHandle.Init.AutoBusOff           = ENABLE;
    canHandle.Init.AutoWakeUp           = DISABLE;
    canHandle.Init.AutoRetransmission   = ENABLE;
    canHandle.Init.ReceiveFifoLocked    = DISABLE;
    canHandle.Init.TransmitFifoPriority = DISABLE;
    canHandle.Init.Mode                 = CAN_MODE_NORMAL;
    canHandle.Init.SyncJumpWidth        = CAN_SJW_1TQ;
    canHandle.Init.TimeSeg1             = ((blt_int32u)tseg1 - 1U) << CAN_BTR_TS1_Pos;
    canHandle.Init.TimeSeg2             = ((blt_int32u)tseg2 - 1U) << CAN_BTR_TS2_Pos;
    canHandle.Init.Prescaler            = prescaler;
    (void)HAL_CAN_Init(&canHandle);

    if ((rxMsgId & 0x80000000U) == 0U)
    {
        rxFilterId   = rxMsgId << CAN_RI0R_STID_Pos;
        rxFilterMask = CAN_RI0R_STID_Msk | CAN_RI0R_IDE | CAN_RI0R_RTR;
    }
    else
    {
        rxMsgId &= ~0x80000000U;
        rxFilterId   = (rxMsgId << CAN_RI0R_EXID_Pos) | CAN_RI0R_IDE;
        rxFilterMask = CAN_RI0R_EXID_Msk | CAN_RI0R_IDE | CAN_RI0R_RTR;
    }

#if (BOOT_COM_CAN_CHANNEL_INDEX == 0)
    filterConfig.FilterBank = 0U;
#else
    filterConfig.FilterBank = 14U;
#endif
    filterConfig.FilterMode           = CAN_FILTERMODE_IDMASK;
    filterConfig.FilterScale          = CAN_FILTERSCALE_32BIT;
    filterConfig.FilterIdHigh         = (rxFilterId >> 16U) & 0x0000FFFFU;
    filterConfig.FilterIdLow          = rxFilterId & 0x0000FFFFU;
    filterConfig.FilterMaskIdHigh     = (rxFilterMask >> 16U) & 0x0000FFFFU;
    filterConfig.FilterMaskIdLow      = rxFilterMask & 0x0000FFFFU;
    filterConfig.FilterFIFOAssignment = CAN_RX_FIFO0;
    filterConfig.FilterActivation     = ENABLE;
    filterConfig.SlaveStartFilterBank = 14U;
    (void)HAL_CAN_ConfigFilter(&canHandle, &filterConfig);
    (void)HAL_CAN_Start(&canHandle);
}

void CanTransmitPacket(blt_int8u *data, blt_int8u len)
{
    blt_int32u txMsgId = BOOT_COM_CAN_TX_MSG_ID;
    CAN_TxHeaderTypeDef txMsgHeader = {0};
    uint32_t txMsgMailbox = 0U;

    if ((txMsgId & 0x80000000U) == 0U)
    {
        txMsgHeader.StdId = txMsgId;
        txMsgHeader.IDE   = CAN_ID_STD;
    }
    else
    {
        txMsgHeader.ExtId = txMsgId & ~0x80000000U;
        txMsgHeader.IDE   = CAN_ID_EXT;
    }
    txMsgHeader.RTR = CAN_RTR_DATA;
    txMsgHeader.DLC = len;

    if (HAL_CAN_AddTxMessage(&canHandle, &txMsgHeader, data, &txMsgMailbox) == HAL_OK)
    {
        blt_int32u start_ms = TimerGet();
        while (HAL_CAN_IsTxMessagePending(&canHandle, txMsgMailbox) != 0U)
        {
            CopService();
            if ((blt_int32u)(TimerGet() - start_ms) >= CAN_MSG_TX_TIMEOUT_MS)
            {
                break;
            }
        }
    }
}

blt_bool CanReceivePacket(blt_int8u *data, blt_int8u *len)
{
    blt_int32u rxMsgId = BOOT_COM_CAN_RX_MSG_ID;
    blt_bool result = BLT_FALSE;
    CAN_RxHeaderTypeDef rxMsgHeader;

    if (HAL_CAN_GetRxFifoFillLevel(&canHandle, CAN_RX_FIFO0) > 0U)
    {
        if (HAL_CAN_GetRxMessage(&canHandle, CAN_RX_FIFO0, &rxMsgHeader, data) == HAL_OK)
        {
            if (rxMsgHeader.RTR == CAN_RTR_DATA)
            {
                if ((rxMsgId & 0x80000000U) == 0U)
                {
                    if ((rxMsgHeader.StdId == rxMsgId) && (rxMsgHeader.IDE == CAN_ID_STD))
                    {
                        result = BLT_TRUE;
                    }
                }
                else
                {
                    rxMsgId &= ~0x80000000U;
                    if ((rxMsgHeader.ExtId == rxMsgId) && (rxMsgHeader.IDE == CAN_ID_EXT))
                    {
                        result = BLT_TRUE;
                    }
                }
            }
        }
    }
    if (result == BLT_TRUE)
    {
        *len = (blt_int8u)rxMsgHeader.DLC;
    }
    return result;
}
#endif /* BOOT_COM_CAN_ENABLE > 0 */
