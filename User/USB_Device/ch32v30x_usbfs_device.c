#include "ch32v30x_usbfs_device.h"
#include <string.h>

const uint8_t *pUSBFS_Descr;

volatile uint8_t USBFS_SetupReqCode;
volatile uint8_t USBFS_SetupReqType;
volatile uint16_t USBFS_SetupReqValue;
volatile uint16_t USBFS_SetupReqIndex;
volatile uint16_t USBFS_SetupReqLen;

volatile uint8_t USBFS_DevConfig;
volatile uint8_t USBFS_DevAddr;
volatile uint8_t USBFS_DevSleepStatus;
volatile uint8_t USBFS_DevEnumStatus;

__attribute__ ((aligned(4))) uint8_t USBFS_EP0_Buf[DEF_USBD_UEP0_SIZE];
__attribute__ ((aligned(4))) uint8_t USBFS_EP1_Buf[DEF_USBD_ENDP1_SIZE];
__attribute__ ((aligned(4))) uint8_t USBFS_EP2_Buf[DEF_USBD_ENDP2_SIZE];
__attribute__ ((aligned(4))) uint8_t USBFS_EP3_Buf[DEF_USBD_ENDP3_SIZE];

volatile uint8_t USBFS_Endp_Busy[DEF_UEP_NUM];

void USBFS_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

typedef struct
{
    uint8_t buffer[USBFS_CDC_RX_BUFFER_LEN];
    volatile uint16_t recv_pos;
    volatile uint16_t send_pos;
    volatile uint16_t remain_count;
} USBFS_CDC_RING_T;

static USBFS_CDC_RING_T s_cdc_rx_ring = {{0}, 0, 0, 0};
static USBFS_CDC_RING_T s_cdc_tx_ring = {{0}, 0, 0, 0};
static uint8_t s_cdc_line_coding[7] = {0x00, 0xC2, 0x01, 0x00, 0x00, 0x00, 0x08};
static volatile uint16_t s_cdc_control_line_state = 0;
static volatile uint16_t s_cdc_send_break = 0;

static void USBFS_CDC_RingReset(USBFS_CDC_RING_T *ring)
{
    ring->recv_pos = 0;
    ring->send_pos = 0;
    ring->remain_count = 0;
}

static uint16_t USBFS_CDC_RxFree(void)
{
    return (uint16_t)(USBFS_CDC_RX_BUFFER_LEN - s_cdc_rx_ring.remain_count);
}

static void USBFS_CDC_RxPush(const uint8_t *buffer, uint16_t length)
{
    while((length > 0U) && (s_cdc_rx_ring.remain_count < USBFS_CDC_RX_BUFFER_LEN))
    {
        s_cdc_rx_ring.buffer[s_cdc_rx_ring.recv_pos] = *buffer++;
        s_cdc_rx_ring.recv_pos++;
        if(s_cdc_rx_ring.recv_pos >= USBFS_CDC_RX_BUFFER_LEN)
        {
            s_cdc_rx_ring.recv_pos = 0;
        }
        s_cdc_rx_ring.remain_count++;
        length--;
    }
}

static uint8_t USBFS_CDC_RxPop(void)
{
    uint8_t data = s_cdc_rx_ring.buffer[s_cdc_rx_ring.send_pos];

    s_cdc_rx_ring.send_pos++;
    if(s_cdc_rx_ring.send_pos >= USBFS_CDC_RX_BUFFER_LEN)
    {
        s_cdc_rx_ring.send_pos = 0;
    }
    s_cdc_rx_ring.remain_count--;

    return data;
}

static uint16_t USBFS_CDC_TxFree(void)
{
    return (uint16_t)(USBFS_CDC_TX_BUFFER_LEN - s_cdc_tx_ring.remain_count);
}

static void USBFS_CDC_TxPush(uint8_t data)
{
    s_cdc_tx_ring.buffer[s_cdc_tx_ring.recv_pos] = data;
    s_cdc_tx_ring.recv_pos++;
    if(s_cdc_tx_ring.recv_pos >= USBFS_CDC_TX_BUFFER_LEN)
    {
        s_cdc_tx_ring.recv_pos = 0;
    }
    s_cdc_tx_ring.remain_count++;
}

static uint8_t USBFS_CDC_TxPop(void)
{
    uint8_t data = s_cdc_tx_ring.buffer[s_cdc_tx_ring.send_pos];

    s_cdc_tx_ring.send_pos++;
    if(s_cdc_tx_ring.send_pos >= USBFS_CDC_TX_BUFFER_LEN)
    {
        s_cdc_tx_ring.send_pos = 0;
    }
    s_cdc_tx_ring.remain_count--;

    return data;
}

static void USBFS_CDC_SetOutEndpointResponse(void)
{
    if(USBFS_CDC_RxFree() >= DEF_USBD_ENDP2_SIZE)
    {
        USBFSD->UEP2_RX_CTRL = (USBFSD->UEP2_RX_CTRL & (uint8_t)~USBFS_UEP_R_RES_MASK) | USBFS_UEP_R_RES_ACK;
    }
    else
    {
        USBFSD->UEP2_RX_CTRL = (USBFSD->UEP2_RX_CTRL & (uint8_t)~USBFS_UEP_R_RES_MASK) | USBFS_UEP_R_RES_NAK;
    }
}

static void USBFS_CDC_TxStartNextPacket(void)
{
    uint16_t tx_len = 0;

    if((USBFS_DevEnumStatus == 0U) ||
       (USBFS_Endp_Busy[DEF_UEP3] != 0U) ||
       (s_cdc_tx_ring.remain_count == 0U))
    {
        return;
    }

    while((tx_len < DEF_USBD_ENDP3_SIZE) && (s_cdc_tx_ring.remain_count > 0U))
    {
        USBFS_EP3_Buf[tx_len++] = USBFS_CDC_TxPop();
    }

    USBFS_Endp_Busy[DEF_UEP3] = 1;
    USBFSD->UEP3_TX_LEN = tx_len;
    USBFSD->UEP3_TX_CTRL = (USBFSD->UEP3_TX_CTRL & (uint8_t)~USBFS_UEP_T_RES_MASK) | USBFS_UEP_T_RES_ACK;
}

static void USBFS_CDC_ResetFifo(void)
{
    USBFS_CDC_RingReset(&s_cdc_rx_ring);
    USBFS_CDC_RingReset(&s_cdc_tx_ring);
}

static void USBFS_SuspendStatusSettleDelay(void)
{
    volatile uint32_t wait_count = SystemCoreClock / 400000U;

    if(wait_count == 0U)
    {
        wait_count = 1U;
    }

    while(wait_count-- != 0U)
    {
        __NOP();
    }
}

void USBFS_RCC_Init(void)
{
#ifdef CH32V30x_D8C
    RCC_USBCLK48MConfig(RCC_USBCLK48MCLKSource_USBPHY);
    RCC_USBHSPLLCLKConfig(RCC_HSBHSPLLCLKSource_HSE);
    RCC_USBHSConfig(RCC_USBPLL_Div2);
    RCC_USBHSPLLCKREFCLKConfig(RCC_USBHSPLLCKREFCLK_4M);
    RCC_USBHSPHYPLLALIVEcmd(ENABLE);
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_USBHS, ENABLE);
#else
    if(SystemCoreClock == 144000000U)
    {
        RCC_USBFSCLKConfig(RCC_USBFSCLKSource_PLLCLK_Div3);
    }
    else if(SystemCoreClock == 96000000U)
    {
        RCC_USBFSCLKConfig(RCC_USBFSCLKSource_PLLCLK_Div2);
    }
    else if(SystemCoreClock == 48000000U)
    {
        RCC_USBFSCLKConfig(RCC_USBFSCLKSource_PLLCLK_Div1);
    }
#endif
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_USBFS, ENABLE);
}

void USBFS_Device_Endp_Init(void)
{
    USBFSD->UEP4_1_MOD = USBFS_UEP1_TX_EN;
    USBFSD->UEP2_3_MOD = USBFS_UEP2_RX_EN | USBFS_UEP3_TX_EN;

    USBFSD->UEP0_DMA = (uint32_t)USBFS_EP0_Buf;
    USBFSD->UEP1_DMA = (uint32_t)USBFS_EP1_Buf;
    USBFSD->UEP2_DMA = (uint32_t)USBFS_EP2_Buf;
    USBFSD->UEP3_DMA = (uint32_t)USBFS_EP3_Buf;

    USBFSD->UEP0_RX_CTRL = USBFS_UEP_R_RES_ACK;
    USBFSD->UEP2_RX_CTRL = USBFS_UEP_R_RES_ACK;

    USBFSD->UEP1_TX_LEN = 0;
    USBFSD->UEP3_TX_LEN = 0;

    USBFSD->UEP0_TX_CTRL = USBFS_UEP_T_RES_NAK;
    USBFSD->UEP1_TX_CTRL = USBFS_UEP_T_RES_NAK;
    USBFSD->UEP3_TX_CTRL = USBFS_UEP_T_RES_NAK;

    for(uint8_t i = 0; i < DEF_UEP_NUM; i++)
    {
        USBFS_Endp_Busy[i] = 0;
    }
}

void USBFS_Device_Init(FunctionalState sta)
{
    if(sta != DISABLE)
    {
        USBFSH->BASE_CTRL = USBFS_UC_RESET_SIE | USBFS_UC_CLR_ALL;
        Delay_Us(10);
        USBFSH->BASE_CTRL = 0x00;
        USBFSD->INT_EN = USBFS_UIE_SUSPEND | USBFS_UIE_BUS_RST | USBFS_UIE_TRANSFER;
        USBFSD->BASE_CTRL = USBFS_UC_DEV_PU_EN | USBFS_UC_INT_BUSY | USBFS_UC_DMA_EN;
        USBFS_Device_Endp_Init();
        USBFSD->UDEV_CTRL = USBFS_UD_PD_DIS | USBFS_UD_PORT_EN;
        NVIC_EnableIRQ(USBFS_IRQn);
    }
    else
    {
        USBFSH->BASE_CTRL = USBFS_UC_RESET_SIE | USBFS_UC_CLR_ALL;
        Delay_Us(10);
        USBFSD->BASE_CTRL = 0x00;
        NVIC_DisableIRQ(USBFS_IRQn);
    }
}

void USBFS_CDC_Init(void)
{
    USBFS_CDC_ResetFifo();
    USBFS_DevConfig = 0;
    USBFS_DevAddr = 0;
    USBFS_DevSleepStatus = 0;
    USBFS_DevEnumStatus = 0;
    USBFS_RCC_Init();
    USBFS_Device_Init(ENABLE);
}

uint8_t USBFS_CDC_IsConfigured(void)
{
    return USBFS_DevEnumStatus;
}

uint16_t USBFS_CDC_RxAvailable(void)
{
    return s_cdc_rx_ring.remain_count;
}

uint16_t USBFS_CDC_Read(uint8_t *buffer, uint16_t length)
{
    uint16_t read_len = 0;

    if(buffer == 0)
    {
        return 0;
    }

    NVIC_DisableIRQ(USBFS_IRQn);
    while((read_len < length) && (s_cdc_rx_ring.remain_count > 0U))
    {
        buffer[read_len++] = USBFS_CDC_RxPop();
    }
    USBFS_CDC_SetOutEndpointResponse();
    NVIC_EnableIRQ(USBFS_IRQn);

    return read_len;
}

uint16_t USBFS_CDC_Write(const uint8_t *data, uint16_t length)
{
    uint16_t write_len = 0;

    if((data == 0) || (USBFS_DevEnumStatus == 0U))
    {
        return 0;
    }

    NVIC_DisableIRQ(USBFS_IRQn);
    while((write_len < length) && (USBFS_CDC_TxFree() > 0U))
    {
        USBFS_CDC_TxPush(data[write_len++]);
    }
    USBFS_CDC_TxStartNextPacket();
    NVIC_EnableIRQ(USBFS_IRQn);

    return write_len;
}

uint8_t USBFS_Endp_DataUp(uint8_t endp, uint8_t *pbuf, uint16_t len, uint8_t mod)
{
    uint8_t endp_mode;
    uint8_t buf_load_offset;

    if((endp < DEF_UEP1) || (endp > DEF_UEP7))
    {
        return 1;
    }

    if(USBFS_Endp_Busy[endp] != 0U)
    {
        return 1;
    }

    if((endp == DEF_UEP1) || (endp == DEF_UEP4))
    {
        endp_mode = USBFSD_UEP_MOD(0);
        if(endp == DEF_UEP1)
        {
            endp_mode = (uint8_t)(endp_mode >> 4);
        }
    }
    else if((endp == DEF_UEP2) || (endp == DEF_UEP3))
    {
        endp_mode = USBFSD_UEP_MOD(1);
        if(endp == DEF_UEP3)
        {
            endp_mode = (uint8_t)(endp_mode >> 4);
        }
    }
    else if((endp == DEF_UEP5) || (endp == DEF_UEP6))
    {
        endp_mode = USBFSD_UEP_MOD(2);
        if(endp == DEF_UEP6)
        {
            endp_mode = (uint8_t)(endp_mode >> 4);
        }
    }
    else
    {
        endp_mode = USBFSD_UEP_MOD(3);
    }

    if((endp_mode & USBFSD_UEP_TX_EN) == 0U)
    {
        return 1;
    }

    buf_load_offset = ((endp_mode & USBFSD_UEP_RX_EN) != 0U) ? 64U : 0U;
    if(buf_load_offset == 0U)
    {
        if(mod == DEF_UEP_DMA_LOAD)
        {
            USBFSD_UEP_DMA(endp) = (uint16_t)(uint32_t)pbuf;
        }
        else
        {
            memcpy(USBFSD_UEP_BUF(endp), pbuf, len);
        }
    }
    else
    {
        memcpy(USBFSD_UEP_BUF(endp) + buf_load_offset, pbuf, len);
    }

    USBFS_Endp_Busy[endp] = 1;
    USBFSD_UEP_TLEN(endp) = len;
    USBFSD_UEP_TX_CTRL(endp) = (USBFSD_UEP_TX_CTRL(endp) & (uint8_t)~USBFS_UEP_T_RES_MASK) | USBFS_UEP_T_RES_ACK;

    return 0;
}

static void USBFS_CtrlIn(void)
{
    uint16_t len;

    if(USBFS_SetupReqLen == 0U)
    {
        USBFSD->UEP0_RX_CTRL = USBFS_UEP_R_TOG | USBFS_UEP_R_RES_ACK;
    }

    if(((USBFS_SetupReqType & USB_REQ_TYP_MASK) != USB_REQ_TYP_STANDARD) &&
       (USBFS_SetupReqCode == CDC_GET_LINE_CODING) &&
       (USBFS_SetupReqLen > 0U))
    {
        len = (USBFS_SetupReqLen >= DEF_USBD_UEP0_SIZE) ? DEF_USBD_UEP0_SIZE : USBFS_SetupReqLen;
        memcpy(USBFS_EP0_Buf, pUSBFS_Descr, len);
        USBFS_SetupReqLen -= len;
        pUSBFS_Descr += len;
        USBFSD->UEP0_TX_LEN = len;
        USBFSD->UEP0_TX_CTRL ^= USBFS_UEP_T_TOG;
        return;
    }

    if((USBFS_SetupReqType & USB_REQ_TYP_MASK) == USB_REQ_TYP_STANDARD)
    {
        switch(USBFS_SetupReqCode)
        {
            case USB_GET_DESCRIPTOR:
                len = (USBFS_SetupReqLen >= DEF_USBD_UEP0_SIZE) ? DEF_USBD_UEP0_SIZE : USBFS_SetupReqLen;
                memcpy(USBFS_EP0_Buf, pUSBFS_Descr, len);
                USBFS_SetupReqLen -= len;
                pUSBFS_Descr += len;
                USBFSD->UEP0_TX_LEN = len;
                USBFSD->UEP0_TX_CTRL ^= USBFS_UEP_T_TOG;
                break;

            case USB_SET_ADDRESS:
                USBFSD->DEV_ADDR = (USBFSD->DEV_ADDR & USBFS_UDA_GP_BIT) | USBFS_DevAddr;
                break;

            default:
                break;
        }
    }
}

static void USBFS_CtrlOut(uint8_t intst)
{
    if((intst & USBFS_UIS_TOG_OK) == 0U)
    {
        return;
    }

    if((USBFS_SetupReqType & USB_REQ_TYP_MASK) != USB_REQ_TYP_STANDARD)
    {
        if(USBFS_SetupReqCode == CDC_SET_LINE_CODING)
        {
            memcpy(s_cdc_line_coding, USBFS_EP0_Buf, sizeof(s_cdc_line_coding));
        }

        USBFS_SetupReqLen = 0;
        USBFSD->UEP0_TX_LEN = 0;
        USBFSD->UEP0_TX_CTRL = USBFS_UEP_T_TOG | USBFS_UEP_T_RES_ACK;
    }
}

static void USBFS_Setup(void)
{
    uint16_t len = 0;
    uint8_t errflag = 0;

    USBFSD->UEP0_TX_CTRL = USBFS_UEP_T_TOG | USBFS_UEP_T_RES_NAK;
    USBFSD->UEP0_RX_CTRL = USBFS_UEP_R_TOG | USBFS_UEP_R_RES_NAK;

    USBFS_SetupReqType = pUSBFS_SetupReqPak->bRequestType;
    USBFS_SetupReqCode = pUSBFS_SetupReqPak->bRequest;
    USBFS_SetupReqLen = pUSBFS_SetupReqPak->wLength;
    USBFS_SetupReqValue = pUSBFS_SetupReqPak->wValue;
    USBFS_SetupReqIndex = pUSBFS_SetupReqPak->wIndex;
    pUSBFS_Descr = 0;

    if((USBFS_SetupReqType & USB_REQ_TYP_MASK) != USB_REQ_TYP_STANDARD)
    {
        if((USBFS_SetupReqType & USB_REQ_TYP_CLASS) == 0U)
        {
            errflag = 0xFF;
        }
        else
        {
            switch(USBFS_SetupReqCode)
            {
                case CDC_GET_LINE_CODING:
                    pUSBFS_Descr = s_cdc_line_coding;
                    len = sizeof(s_cdc_line_coding);
                    if(USBFS_SetupReqLen > len)
                    {
                        USBFS_SetupReqLen = len;
                    }
                    len = (USBFS_SetupReqLen >= DEF_USBD_UEP0_SIZE) ? DEF_USBD_UEP0_SIZE : USBFS_SetupReqLen;
                    memcpy(USBFS_EP0_Buf, pUSBFS_Descr, len);
                    pUSBFS_Descr += len;
                    break;

                case CDC_SET_LINE_CODING:
                    if(USBFS_SetupReqLen != sizeof(s_cdc_line_coding))
                    {
                        errflag = 0xFF;
                    }
                    break;

                case CDC_SET_LINE_CTLSTE:
                    s_cdc_control_line_state = USBFS_SetupReqValue;
                    USBFS_SetupReqLen = 0;
                    break;

                case CDC_SEND_BREAK:
                    s_cdc_send_break = USBFS_SetupReqValue;
                    USBFS_SetupReqLen = 0;
                    break;

                default:
                    errflag = 0xFF;
                    break;
            }
        }
    }
    else
    {
        switch(USBFS_SetupReqCode)
        {
            case USB_GET_DESCRIPTOR:
                switch((uint8_t)(USBFS_SetupReqValue >> 8))
                {
                    case USB_DESCR_TYP_DEVICE:
                        pUSBFS_Descr = MyDevDescr;
                        len = DEF_USBD_DEVICE_DESC_LEN;
                        break;

                    case USB_DESCR_TYP_CONFIG:
                        pUSBFS_Descr = MyCfgDescr;
                        len = DEF_USBD_CONFIG_DESC_LEN;
                        break;

                    case USB_DESCR_TYP_STRING:
                        switch((uint8_t)(USBFS_SetupReqValue & 0xFFU))
                        {
                            case DEF_STRING_DESC_LANG:
                                pUSBFS_Descr = MyLangDescr;
                                len = DEF_USBD_LANG_DESC_LEN;
                                break;

                            case DEF_STRING_DESC_MANU:
                                pUSBFS_Descr = MyManuInfo;
                                len = DEF_USBD_MANU_DESC_LEN;
                                break;

                            case DEF_STRING_DESC_PROD:
                                pUSBFS_Descr = MyProdInfo;
                                len = DEF_USBD_PROD_DESC_LEN;
                                break;

                            case DEF_STRING_DESC_SERN:
                                pUSBFS_Descr = MySerNumInfo;
                                len = DEF_USBD_SN_DESC_LEN;
                                break;

                            default:
                                errflag = 0xFF;
                                break;
                        }
                        break;

                    default:
                        errflag = 0xFF;
                        break;
                }

                if(errflag == 0U)
                {
                    if(USBFS_SetupReqLen > len)
                    {
                        USBFS_SetupReqLen = len;
                    }
                    len = (USBFS_SetupReqLen >= DEF_USBD_UEP0_SIZE) ? DEF_USBD_UEP0_SIZE : USBFS_SetupReqLen;
                    memcpy(USBFS_EP0_Buf, pUSBFS_Descr, len);
                    pUSBFS_Descr += len;
                }
                break;

            case USB_SET_ADDRESS:
                USBFS_DevAddr = (uint8_t)(USBFS_SetupReqValue & 0xFFU);
                break;

            case USB_GET_CONFIGURATION:
                USBFS_EP0_Buf[0] = USBFS_DevConfig;
                if(USBFS_SetupReqLen > 1U)
                {
                    USBFS_SetupReqLen = 1;
                }
                break;

            case USB_SET_CONFIGURATION:
                USBFS_DevConfig = (uint8_t)(USBFS_SetupReqValue & 0xFFU);
                USBFS_DevEnumStatus = (USBFS_DevConfig != 0U) ? 1U : 0U;
                if(USBFS_DevEnumStatus != 0U)
                {
                    USBFS_CDC_TxStartNextPacket();
                }
                else
                {
                    USBFS_CDC_ResetFifo();
                }
                break;

            case USB_CLEAR_FEATURE:
                if((USBFS_SetupReqType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_DEVICE)
                {
                    if((uint8_t)(USBFS_SetupReqValue & 0xFFU) == USB_REQ_FEAT_REMOTE_WAKEUP)
                    {
                        USBFS_DevSleepStatus &= (uint8_t)~0x01U;
                    }
                    else
                    {
                        errflag = 0xFF;
                    }
                }
                else if((USBFS_SetupReqType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_ENDP)
                {
                    if((uint8_t)(USBFS_SetupReqValue & 0xFFU) == USB_REQ_FEAT_ENDP_HALT)
                    {
                        switch((uint8_t)(USBFS_SetupReqIndex & 0xFFU))
                        {
                            case (DEF_UEP_IN | DEF_UEP1):
                                USBFSD->UEP1_TX_CTRL = USBFS_UEP_T_RES_NAK;
                                break;

                            case (DEF_UEP_OUT | DEF_UEP2):
                                USBFSD->UEP2_RX_CTRL = USBFS_UEP_R_RES_ACK;
                                break;

                            case (DEF_UEP_IN | DEF_UEP3):
                                USBFSD->UEP3_TX_CTRL = USBFS_UEP_T_RES_NAK;
                                break;

                            default:
                                errflag = 0xFF;
                                break;
                        }
                    }
                    else
                    {
                        errflag = 0xFF;
                    }
                }
                else
                {
                    errflag = 0xFF;
                }
                break;

            case USB_SET_FEATURE:
                if((USBFS_SetupReqType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_DEVICE)
                {
                    if(((uint8_t)(USBFS_SetupReqValue & 0xFFU) == USB_REQ_FEAT_REMOTE_WAKEUP) &&
                       ((MyCfgDescr[7] & 0x20U) != 0U))
                    {
                        USBFS_DevSleepStatus |= 0x01U;
                    }
                    else
                    {
                        errflag = 0xFF;
                    }
                }
                else if((USBFS_SetupReqType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_ENDP)
                {
                    if((uint8_t)(USBFS_SetupReqValue & 0xFFU) == USB_REQ_FEAT_ENDP_HALT)
                    {
                        switch((uint8_t)(USBFS_SetupReqIndex & 0xFFU))
                        {
                            case (DEF_UEP_IN | DEF_UEP1):
                                USBFSD->UEP1_TX_CTRL = (USBFSD->UEP1_TX_CTRL & (uint8_t)~USBFS_UEP_T_RES_MASK) | USBFS_UEP_T_RES_STALL;
                                break;

                            case (DEF_UEP_OUT | DEF_UEP2):
                                USBFSD->UEP2_RX_CTRL = (USBFSD->UEP2_RX_CTRL & (uint8_t)~USBFS_UEP_R_RES_MASK) | USBFS_UEP_R_RES_STALL;
                                break;

                            case (DEF_UEP_IN | DEF_UEP3):
                                USBFSD->UEP3_TX_CTRL = (USBFSD->UEP3_TX_CTRL & (uint8_t)~USBFS_UEP_T_RES_MASK) | USBFS_UEP_T_RES_STALL;
                                break;

                            default:
                                errflag = 0xFF;
                                break;
                        }
                    }
                    else
                    {
                        errflag = 0xFF;
                    }
                }
                else
                {
                    errflag = 0xFF;
                }
                break;

            case USB_GET_INTERFACE:
                USBFS_EP0_Buf[0] = 0x00;
                if(USBFS_SetupReqLen > 1U)
                {
                    USBFS_SetupReqLen = 1;
                }
                break;

            case USB_SET_INTERFACE:
                break;

            case USB_GET_STATUS:
                USBFS_EP0_Buf[0] = 0x00;
                USBFS_EP0_Buf[1] = 0x00;
                if((USBFS_SetupReqType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_DEVICE)
                {
                    if((USBFS_DevSleepStatus & 0x01U) != 0U)
                    {
                        USBFS_EP0_Buf[0] = 0x02;
                    }
                }
                else if((USBFS_SetupReqType & USB_REQ_RECIP_MASK) == USB_REQ_RECIP_ENDP)
                {
                    switch((uint8_t)(USBFS_SetupReqIndex & 0xFFU))
                    {
                        case (DEF_UEP_IN | DEF_UEP1):
                            if((USBFSD->UEP1_TX_CTRL & USBFS_UEP_T_RES_MASK) == USBFS_UEP_T_RES_STALL)
                            {
                                USBFS_EP0_Buf[0] = 0x01;
                            }
                            break;

                        case (DEF_UEP_OUT | DEF_UEP2):
                            if((USBFSD->UEP2_RX_CTRL & USBFS_UEP_R_RES_MASK) == USBFS_UEP_R_RES_STALL)
                            {
                                USBFS_EP0_Buf[0] = 0x01;
                            }
                            break;

                        case (DEF_UEP_IN | DEF_UEP3):
                            if((USBFSD->UEP3_TX_CTRL & USBFS_UEP_T_RES_MASK) == USBFS_UEP_T_RES_STALL)
                            {
                                USBFS_EP0_Buf[0] = 0x01;
                            }
                            break;

                        default:
                            errflag = 0xFF;
                            break;
                    }
                }
                else
                {
                    errflag = 0xFF;
                }

                if(USBFS_SetupReqLen > 2U)
                {
                    USBFS_SetupReqLen = 2;
                }
                break;

            default:
                errflag = 0xFF;
                break;
        }
    }

    if(errflag != 0U)
    {
        USBFSD->UEP0_TX_CTRL = USBFS_UEP_T_TOG | USBFS_UEP_T_RES_STALL;
        USBFSD->UEP0_RX_CTRL = USBFS_UEP_R_TOG | USBFS_UEP_R_RES_STALL;
    }
    else
    {
        if((USBFS_SetupReqType & DEF_UEP_IN) != 0U)
        {
            len = (USBFS_SetupReqLen > DEF_USBD_UEP0_SIZE) ? DEF_USBD_UEP0_SIZE : USBFS_SetupReqLen;
            USBFS_SetupReqLen -= len;
            USBFSD->UEP0_TX_LEN = len;
            USBFSD->UEP0_TX_CTRL = USBFS_UEP_T_TOG | USBFS_UEP_T_RES_ACK;
        }
        else
        {
            if(USBFS_SetupReqLen == 0U)
            {
                USBFSD->UEP0_TX_LEN = 0;
                USBFSD->UEP0_TX_CTRL = USBFS_UEP_T_TOG | USBFS_UEP_T_RES_ACK;
            }
            else
            {
                USBFSD->UEP0_RX_CTRL = USBFS_UEP_R_TOG | USBFS_UEP_R_RES_ACK;
            }
        }
    }
}

void USBFS_IRQHandler(void)
{
    uint8_t intflag;
    uint8_t intst;

    intflag = USBFSD->INT_FG;
    intst = USBFSD->INT_ST;

    if((intflag & USBFS_UIF_TRANSFER) != 0U)
    {
        switch(intst & USBFS_UIS_TOKEN_MASK)
        {
            case USBFS_UIS_TOKEN_IN:
                switch(intst & (USBFS_UIS_TOKEN_MASK | USBFS_UIS_ENDP_MASK))
                {
                    case (USBFS_UIS_TOKEN_IN | DEF_UEP0):
                        USBFS_CtrlIn();
                        break;

                    case (USBFS_UIS_TOKEN_IN | DEF_UEP1):
                        USBFSD->UEP1_TX_CTRL ^= USBFS_UEP_T_TOG;
                        USBFSD->UEP1_TX_CTRL = (USBFSD->UEP1_TX_CTRL & (uint8_t)~USBFS_UEP_T_RES_MASK) | USBFS_UEP_T_RES_NAK;
                        USBFS_Endp_Busy[DEF_UEP1] = 0;
                        break;

                    case (USBFS_UIS_TOKEN_IN | DEF_UEP3):
                        USBFSD->UEP3_TX_CTRL ^= USBFS_UEP_T_TOG;
                        USBFSD->UEP3_TX_CTRL = (USBFSD->UEP3_TX_CTRL & (uint8_t)~USBFS_UEP_T_RES_MASK) | USBFS_UEP_T_RES_NAK;
                        USBFS_Endp_Busy[DEF_UEP3] = 0;
                        USBFS_CDC_TxStartNextPacket();
                        break;

                    default:
                        break;
                }
                break;

            case USBFS_UIS_TOKEN_OUT:
                switch(intst & (USBFS_UIS_TOKEN_MASK | USBFS_UIS_ENDP_MASK))
                {
                    case (USBFS_UIS_TOKEN_OUT | DEF_UEP0):
                        USBFS_CtrlOut(intst);
                        break;

                    case (USBFS_UIS_TOKEN_OUT | DEF_UEP2):
                        if((intst & USBFS_UIS_TOG_OK) != 0U)
                        {
                            USBFSD->UEP2_RX_CTRL ^= USBFS_UEP_R_TOG;
                            USBFS_CDC_RxPush(USBFS_EP2_Buf, USBFSD->RX_LEN);
                        }
                        USBFS_CDC_SetOutEndpointResponse();
                        break;

                    default:
                        break;
                }
                break;

            case USBFS_UIS_TOKEN_SETUP:
                USBFS_Setup();
                break;

            case USBFS_UIS_TOKEN_SOF:
                break;

            default:
                break;
        }

        USBFSD->INT_FG = USBFS_UIF_TRANSFER;
    }
    else if((intflag & USBFS_UIF_BUS_RST) != 0U)
    {
        USBFS_DevConfig = 0;
        USBFS_DevAddr = 0;
        USBFS_DevSleepStatus = 0;
        USBFS_DevEnumStatus = 0;

        USBFSD->DEV_ADDR = 0;
        USBFS_CDC_ResetFifo();
        USBFS_Device_Endp_Init();
        USBFSD->INT_FG = USBFS_UIF_BUS_RST;
    }
    else if((intflag & USBFS_UIF_SUSPEND) != 0U)
    {
        USBFSD->INT_FG = USBFS_UIF_SUSPEND;
        USBFS_SuspendStatusSettleDelay();
        // Delay_Us(10);

        if((USBFSD->MIS_ST & USBFS_UMS_SUSPEND) != 0U)
        {
            USBFS_DevSleepStatus |= 0x02U;
        }
        else
        {
            USBFS_DevSleepStatus &= (uint8_t)~0x02U;
        }
    }
    else
    {
        USBFSD->INT_FG = intflag;
    }
}

void USBFS_Send_Resume(void)
{
}

void USBFS_Sleep_Wakeup_Operate(void)
{
}
