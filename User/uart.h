#ifndef __UART_H
#define __UART_H

#include "debug.h"

/* ========================== UART6 参数配置（串口屏） ========================== */
#ifndef UART6_DEFAULT_BAUDRATE
#define UART6_DEFAULT_BAUDRATE    115200U   /* 默认波特率                          */
#endif

#ifndef UART6_RX_BUFFER_LEN
#define UART6_RX_BUFFER_LEN       128U      /* DMA 双缓冲区单侧长度                */
#endif

#ifndef UART6_RING_BUFFER_LEN
#define UART6_RING_BUFFER_LEN     1024U     /* 环形缓冲区总长度                    */
#endif

/* ========================== UART3 参数配置（负载仪下发指令） ========================== */
#ifndef UART3_DEFAULT_BAUDRATE
#define UART3_DEFAULT_BAUDRATE    115200U   /* 默认波特率                          */
#endif

#ifndef UART3_RING_BUFFER_LEN
#define UART3_RING_BUFFER_LEN     512U      /* RX 环形缓冲区总长度                 */
#endif

#ifndef UART3_TX_RING_BUFFER_LEN
#define UART3_TX_RING_BUFFER_LEN  1024U     /* TX 环形缓冲区总长度                 */
#endif

/* ========================== UART2 参数配置（负载仪） ========================== */
#ifndef UART2_DEFAULT_BAUDRATE
#define UART2_DEFAULT_BAUDRATE    115200U   /* 默认波特率                          */
#endif

#ifndef UART2_RING_BUFFER_LEN
#define UART2_RING_BUFFER_LEN     512U      /* RX 环形缓冲区总长度                 */
#endif

#ifndef UART2_TX_RING_BUFFER_LEN
#define UART2_TX_RING_BUFFER_LEN  1024U     /* TX 环形缓冲区总长度                 */
#endif

/* ========================== DMA 通道别名 ========================== */
#define UART6_RX_DMA_CH     DMA2_Channel7   /* UART6 RX 使用 DMA2 通道7            */
#define UART6_RX_DMA_TC_IT  DMA2_IT_TC7     /* 对应的传输完成中断标志              */

/* ========================== 结构体定义 ========================== */

/* UART6 DMA 双缓冲控制结构体 */
typedef struct
{
    volatile uint8_t dma_use_buffer;        /* 当前 DMA 正在使用的缓冲区索引       */
    uint8_t rx_buffer[2][UART6_RX_BUFFER_LEN]; /* 双缓冲区                          */
} UART6_DMA_CTRL_T;

/* ========================== 全局变量声明 ========================== */

/* ch32v30x_it.c 中 IRQ 处理函数需要访问此变量 */
extern UART6_DMA_CTRL_T s_uart6_dma_ctrl;

/* ========================== 内部函数声明（供 ch32v30x_it.c 使用） ========================== */

void UART2_RxBufferPush(uint8_t data);
void UART3_RxBufferPush(uint8_t data);
uint8_t UART2_TxIsrPop(void);                 /* TXE ISR 从 TX 队列弹出一字节并发送  */
uint8_t UART3_TxIsrPop(void);
void UART6_RxBufferPush(const uint8_t *buffer, uint16_t len);
void UART6_DmaRxRestartWithNextBuffer(uint16_t *rx_len, uint8_t *old_buffer);

/* ========================== 公开 API ========================== */

/* ---------- UART2（电子负载仪通信，RXNE + TXE 中断模式） ---------- */
void     UART2_Init(uint32_t baudrate);
void     UART2_SendBuffer(const uint8_t *data, uint16_t length);
void     UART2_TxPush(const uint8_t *data, uint16_t length);  /* 非阻塞，入 TX 队列 */
uint16_t UART2_RxAvailable(void);
uint16_t UART2_Read(uint8_t *buffer, uint16_t length);
uint8_t  UART2_ReadByte(void);

/* ---------- UART3（负载仪指令下发，PB10=TX PB11=RX，RXNE + TXE 中断模式） ---------- */
void     UART3_Init(uint32_t baudrate);
void     UART3_SendBuffer(const uint8_t *data, uint16_t length);
void     UART3_TxPush(const uint8_t *data, uint16_t length);  /* 非阻塞，入 TX 队列 */
uint16_t UART3_RxAvailable(void);
uint16_t UART3_Read(uint8_t *buffer, uint16_t length);
uint8_t  UART3_ReadByte(void);

/* ---------- UART6（串口屏通信，IDLE 中断 + DMA 双缓冲模式） ---------- */
void     UART6_Init(uint32_t baudrate);
void     UART6_DMA_RX_Init(void);
void     UART6_SendBuffer(const uint8_t *data, uint16_t length);
uint16_t UART6_RxAvailable(void);
uint16_t UART6_Read(uint8_t *buffer, uint16_t length);
uint8_t  UART6_ReadByte(void);

/* ---------- TJCScreen 适配接口 ---------- */
void TJCScreenUART6Init(uint32_t baudrate);
void TJCScreenUART6SendBuffer(const uint8_t *data, uint16_t length);

#endif
