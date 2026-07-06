#ifndef __CH32V30X_USBFS_DEVICE_H_
#define __CH32V30X_USBFS_DEVICE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "debug.h"
#include "usb_desc.h"
#include "ch32v30x_usb.h"

/* ========================== 结构体属性 ========================== */
#ifndef __PACKED
#define __PACKED                     __attribute__((packed))
#endif

/* ========================== 端点定义 ========================== */
#define DEF_UEP_IN                   0x80U   /* IN 方向标志                        */
#define DEF_UEP_OUT                  0x00U   /* OUT 方向标志                       */
#define DEF_UEP0                     0x00U   /* 端点0：控制传输                     */
#define DEF_UEP1                     0x01U   /* 端点1：IN（中断上报）               */
#define DEF_UEP2                     0x02U   /* 端点2：OUT（CDC 数据接收）           */
#define DEF_UEP3                     0x03U   /* 端点3：IN（CDC 数据发送）            */
#define DEF_UEP4                     0x04U
#define DEF_UEP5                     0x05U
#define DEF_UEP6                     0x06U
#define DEF_UEP7                     0x07U
#define DEF_UEP_NUM                  8U

/* ========================== USBFS 端点寄存器访问宏 ========================== */
#define USBFSD_UEP_MOD_BASE          0x5000000CU
#define USBFSD_UEP_DMA_BASE          0x50000010U
#define USBFSD_UEP_LEN_BASE          0x50000030U
#define USBFSD_UEP_CTL_BASE          0x50000032U
#define USBFSD_UEP_RX_EN             0x08U
#define USBFSD_UEP_TX_EN             0x04U
#define USBFSD_UEP_BUF_MOD           0x01U
#define DEF_UEP_DMA_LOAD             0U
#define DEF_UEP_CPY_LOAD             1U
#define USBFSD_UEP_MOD(n)            (*((volatile uint8_t *)(USBFSD_UEP_MOD_BASE + (n))))
#define USBFSD_UEP_TX_CTRL(n)        (*((volatile uint8_t *)(USBFSD_UEP_CTL_BASE + ((n) * 0x04U))))
#define USBFSD_UEP_RX_CTRL(n)        (*((volatile uint8_t *)(USBFSD_UEP_CTL_BASE + ((n) * 0x04U) + 1U)))
#define USBFSD_UEP_DMA(n)            (*((volatile uint32_t *)(USBFSD_UEP_DMA_BASE + ((n) * 0x04U))))
#define USBFSD_UEP_BUF(n)            ((uint8_t *)(*((volatile uint32_t *)(USBFSD_UEP_DMA_BASE + ((n) * 0x04U))) + 0x20000000U))
#define USBFSD_UEP_TLEN(n)           (*((volatile uint16_t *)(USBFSD_UEP_LEN_BASE + ((n) * 0x04U))))

/* ========================== CDC 缓冲区长度 ========================== */
#ifndef USBFS_CDC_RX_BUFFER_LEN
#define USBFS_CDC_RX_BUFFER_LEN      512U    /* CDC 接收环形缓冲区长度              */
#endif

#ifndef USBFS_CDC_TX_BUFFER_LEN
#define USBFS_CDC_TX_BUFFER_LEN      512U    /* CDC 发送环形缓冲区长度              */
#endif

#define pUSBFS_SetupReqPak           ((PUSB_SETUP_REQ)USBFS_EP0_Buf)

/* ========================== 全局变量声明 ========================== */
extern const uint8_t *pUSBFS_Descr;

extern volatile uint8_t USBFS_SetupReqCode;
extern volatile uint8_t USBFS_SetupReqType;
extern volatile uint16_t USBFS_SetupReqValue;
extern volatile uint16_t USBFS_SetupReqIndex;
extern volatile uint16_t USBFS_SetupReqLen;

extern volatile uint8_t USBFS_DevConfig;
extern volatile uint8_t USBFS_DevAddr;
extern volatile uint8_t USBFS_DevSleepStatus;
extern volatile uint8_t USBFS_DevEnumStatus;

extern __attribute__ ((aligned(4))) uint8_t USBFS_EP0_Buf[];
extern __attribute__ ((aligned(4))) uint8_t USBFS_EP1_Buf[];
extern __attribute__ ((aligned(4))) uint8_t USBFS_EP2_Buf[];
extern __attribute__ ((aligned(4))) uint8_t USBFS_EP3_Buf[];
extern volatile uint8_t USBFS_Endp_Busy[];

/* ========================== 公开 API ========================== */
void     USBFS_RCC_Init(void);
void     USBFS_Device_Init(FunctionalState sta);
void     USBFS_Device_Endp_Init(void);
void     USBFS_CDC_Init(void);
uint8_t  USBFS_CDC_IsConfigured(void);
uint16_t USBFS_CDC_RxAvailable(void);
uint16_t USBFS_CDC_Read(uint8_t *buffer, uint16_t length);
uint16_t USBFS_CDC_Write(const uint8_t *data, uint16_t length);
uint8_t  USBFS_Endp_DataUp(uint8_t endp, uint8_t *pbuf, uint16_t len, uint8_t mod);
void     USBFS_Send_Resume(void);
void     USBFS_Sleep_Wakeup_Operate(void);

/* ========================== 内部函数（供 ch32v30x_it.c 中断处理使用） ========================== */
void USBFS_CtrlIn(void);
void USBFS_CtrlOut(uint8_t intst);
void USBFS_Setup(void);
void USBFS_CDC_TxStartNextPacket(void);
void USBFS_CDC_RxPush(const uint8_t *buffer, uint16_t length);
void USBFS_CDC_SetOutEndpointResponse(void);
void USBFS_CDC_ResetFifo(void);
void USBFS_SuspendStatusSettleDelay(void);

#ifdef __cplusplus
}
#endif

#endif
