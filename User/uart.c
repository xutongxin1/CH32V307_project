#include "debug.h"
#include "uart.h"
#include <string.h>

/* ========================== 局部类型定义 ========================== */

/* UART6 环形缓冲区控制结构体 */
typedef struct
{
    uint8_t buffer[UART6_RING_BUFFER_LEN];
    volatile uint16_t recv_pos;       /* 写入位置 */
    volatile uint16_t send_pos;       /* 读出位置 */
    volatile uint16_t remain_count;   /* 待读取字节数 */
} UART6_RING_BUFFER_T;

/* UART3 RX 环形缓冲区控制结构体 */
typedef struct
{
    uint8_t buffer[UART3_RING_BUFFER_LEN];
    volatile uint16_t recv_pos;       /* 写入位置 */
    volatile uint16_t send_pos;       /* 读出位置 */
    volatile uint16_t remain_count;   /* 待读取字节数 */
} UART3_RX_RING_BUFFER_T;

/* UART3 TX 环形缓冲区控制结构体 */
typedef struct
{
    uint8_t buffer[UART3_TX_RING_BUFFER_LEN];
    volatile uint16_t recv_pos;       /* 写入位置 */
    volatile uint16_t send_pos;       /* 读出位置 */
    volatile uint16_t remain_count;   /* 待读取字节数 */
} UART3_TX_RING_BUFFER_T;

/* UART2 RX 环形缓冲区控制结构体 */
typedef struct
{
    uint8_t buffer[UART2_RING_BUFFER_LEN];
    volatile uint16_t recv_pos;       /* 写入位置 */
    volatile uint16_t send_pos;       /* 读出位置 */
    volatile uint16_t remain_count;   /* 待读取字节数 */
} UART2_RX_RING_BUFFER_T;

/* UART2 TX 环形缓冲区控制结构体 */
typedef struct
{
    uint8_t buffer[UART2_TX_RING_BUFFER_LEN];
    volatile uint16_t recv_pos;       /* 写入位置 */
    volatile uint16_t send_pos;       /* 读出位置 */
    volatile uint16_t remain_count;   /* 待读取字节数 */
} UART2_TX_RING_BUFFER_T;

/* ========================== 模块级全局变量 ========================== */

static volatile uint8_t s_uart2_initialized = 0;
static UART2_RX_RING_BUFFER_T s_uart2_rx_ring = {{0}, 0, 0, 0};
static UART2_TX_RING_BUFFER_T s_uart2_tx_ring = {{0}, 0, 0, 0};
static volatile uint8_t s_uart3_initialized = 0;
static UART3_RX_RING_BUFFER_T s_uart3_rx_ring = {{0}, 0, 0, 0};
static UART3_TX_RING_BUFFER_T s_uart3_tx_ring = {{0}, 0, 0, 0};
UART6_DMA_CTRL_T s_uart6_dma_ctrl = {0};               /* 非 static：ch32v30x_it.c 中 IRQ Handler 访问 */
static UART6_RING_BUFFER_T s_uart6_ring_buffer = {{0}, 0, 0, 0};

/* ========================== UART2 环形缓冲区操作 ========================== */

/*********************************************************************
 * @fn      UART2_RxBufferPush
 *
 * @brief   向 UART2 环形缓冲区推送一个字节。
 *           缓冲区满时静默丢弃。
 *
 * @param   data - 要写入的字节
 * @return  无
 */
void UART2_RxBufferPush(uint8_t data)
{
    if(s_uart2_rx_ring.remain_count >= UART2_RING_BUFFER_LEN)
    {
        return;
    }

    s_uart2_rx_ring.buffer[s_uart2_rx_ring.recv_pos] = data;
    s_uart2_rx_ring.recv_pos++;
    if(s_uart2_rx_ring.recv_pos >= UART2_RING_BUFFER_LEN)
    {
        s_uart2_rx_ring.recv_pos = 0;
    }

    s_uart2_rx_ring.remain_count++;
}

/*********************************************************************
 * @fn      UART2_RxBufferPop
 *
 * @brief   从 UART2 环形缓冲区弹出一个字节。
 *           调用者需确保缓冲区非空（通过 UART2_RxAvailable 检查）。
 *
 * @return  弹出的字节
 */
static uint8_t UART2_RxBufferPop(void)
{
    uint8_t data = s_uart2_rx_ring.buffer[s_uart2_rx_ring.send_pos];

    s_uart2_rx_ring.send_pos++;
    if(s_uart2_rx_ring.send_pos >= UART2_RING_BUFFER_LEN)
    {
        s_uart2_rx_ring.send_pos = 0;
    }

    s_uart2_rx_ring.remain_count--;
    return data;
}

/* ========================== UART3 环形缓冲区操作 ========================== */

/*********************************************************************
 * @fn      UART3_RxBufferPush
 *
 * @brief   向 UART3 环形缓冲区推送一个字节。
 *           缓冲区满时静默丢弃。
 *
 * @param   data - 要写入的字节
 * @return  无
 */
void UART3_RxBufferPush(uint8_t data)
{
    if(s_uart3_rx_ring.remain_count >= UART3_RING_BUFFER_LEN)
    {
        return;
    }

    s_uart3_rx_ring.buffer[s_uart3_rx_ring.recv_pos] = data;
    s_uart3_rx_ring.recv_pos++;
    if(s_uart3_rx_ring.recv_pos >= UART3_RING_BUFFER_LEN)
    {
        s_uart3_rx_ring.recv_pos = 0;
    }

    s_uart3_rx_ring.remain_count++;
}

/*********************************************************************
 * @fn      UART3_RxBufferPop
 *
 * @brief   从 UART3 环形缓冲区弹出一个字节。
 *           调用者需确保缓冲区非空（通过 UART3_RxAvailable 检查）。
 *
 * @return  弹出的字节
 */
static uint8_t UART3_RxBufferPop(void)
{
    uint8_t data = s_uart3_rx_ring.buffer[s_uart3_rx_ring.send_pos];

    s_uart3_rx_ring.send_pos++;
    if(s_uart3_rx_ring.send_pos >= UART3_RING_BUFFER_LEN)
    {
        s_uart3_rx_ring.send_pos = 0;
    }

    s_uart3_rx_ring.remain_count--;
    return data;
}

/* ========================== UART2 TX 队列操作（中断驱动发送） ========================== */

/*********************************************************************
 * @fn      UART2_TxPush
 *
 * @brief   向 UART2 TX 环形队列推送数据（非阻塞）。
 *           若队列之前为空，使能 TXE 中断启动发送。
 *           空间不足时静默截断。
 *
 * @param   data - 源数据指针
 * @param   len  - 数据长度
 * @return  无
 */
void UART2_TxPush(const uint8_t *data, uint16_t len)
{
    uint16_t free_cnt;

    if((data == 0) || (len == 0U))
    {
        return;
    }

    NVIC_DisableIRQ(USART2_IRQn);

    free_cnt = UART2_TX_RING_BUFFER_LEN - s_uart2_tx_ring.remain_count;
    if(len > free_cnt)
    {
        len = free_cnt;
    }

    if(len > 0U)
    {
        uint8_t was_empty = (s_uart2_tx_ring.remain_count == 0U) ? 1U : 0U;

        /* 判断是否需要环形折返 */
        if((UART2_TX_RING_BUFFER_LEN - s_uart2_tx_ring.recv_pos) >= len)
        {
            memcpy(&(s_uart2_tx_ring.buffer[s_uart2_tx_ring.recv_pos]), data, len);
            s_uart2_tx_ring.recv_pos += len;
            if(s_uart2_tx_ring.recv_pos >= UART2_TX_RING_BUFFER_LEN)
            {
                s_uart2_tx_ring.recv_pos = 0;
            }
        }
        else
        {
            uint16_t tail = UART2_TX_RING_BUFFER_LEN - s_uart2_tx_ring.recv_pos;
            uint16_t head = len - tail;
            memcpy(&(s_uart2_tx_ring.buffer[s_uart2_tx_ring.recv_pos]), data, tail);
            memcpy(s_uart2_tx_ring.buffer, &(data[tail]), head);
            s_uart2_tx_ring.recv_pos = head;
        }

        s_uart2_tx_ring.remain_count += len;

        /* 队列从空变非空 → 启动 TXE 中断发送 */
        if(was_empty != 0U)
        {
            USART_ITConfig(USART2, USART_IT_TXE, ENABLE);
        }
    }

    NVIC_EnableIRQ(USART2_IRQn);
}

/*********************************************************************
 * @fn      UART2_TxIsrPop
 *
 * @brief   TXE ISR 调用：从 TX 队列弹出一字节写入 USART。
 *           队列空时自动关闭 TXE 中断。
 *
 * @return  1 = 已发送一字节, 0 = 队列为空（TXE 已关闭）
 */
uint8_t UART2_TxIsrPop(void)
{
    if(s_uart2_tx_ring.remain_count == 0U)
    {
        USART_ITConfig(USART2, USART_IT_TXE, DISABLE);
        return 0;
    }

    USART_SendData(USART2, s_uart2_tx_ring.buffer[s_uart2_tx_ring.send_pos]);
    s_uart2_tx_ring.send_pos++;
    if(s_uart2_tx_ring.send_pos >= UART2_TX_RING_BUFFER_LEN)
    {
        s_uart2_tx_ring.send_pos = 0;
    }
    s_uart2_tx_ring.remain_count--;

    if(s_uart2_tx_ring.remain_count == 0U)
    {
        USART_ITConfig(USART2, USART_IT_TXE, DISABLE);
    }

    return 1;
}

/* ========================== UART3 TX 队列操作（中断驱动发送） ========================== */

/*********************************************************************
 * @fn      UART3_TxPush
 *
 * @brief   向 UART3 TX 环形队列推送数据（非阻塞）。
 *
 * @param   data - 源数据指针
 * @param   len  - 数据长度
 * @return  无
 */
void UART3_TxPush(const uint8_t *data, uint16_t len)
{
    uint16_t free_cnt;

    if((data == 0) || (len == 0U))
    {
        return;
    }

    NVIC_DisableIRQ(USART3_IRQn);

    free_cnt = UART3_TX_RING_BUFFER_LEN - s_uart3_tx_ring.remain_count;
    if(len > free_cnt)
    {
        len = free_cnt;
    }

    if(len > 0U)
    {
        uint8_t was_empty = (s_uart3_tx_ring.remain_count == 0U) ? 1U : 0U;

        if((UART3_TX_RING_BUFFER_LEN - s_uart3_tx_ring.recv_pos) >= len)
        {
            memcpy(&(s_uart3_tx_ring.buffer[s_uart3_tx_ring.recv_pos]), data, len);
            s_uart3_tx_ring.recv_pos += len;
            if(s_uart3_tx_ring.recv_pos >= UART3_TX_RING_BUFFER_LEN)
            {
                s_uart3_tx_ring.recv_pos = 0;
            }
        }
        else
        {
            uint16_t tail = UART3_TX_RING_BUFFER_LEN - s_uart3_tx_ring.recv_pos;
            uint16_t head = len - tail;
            memcpy(&(s_uart3_tx_ring.buffer[s_uart3_tx_ring.recv_pos]), data, tail);
            memcpy(s_uart3_tx_ring.buffer, &(data[tail]), head);
            s_uart3_tx_ring.recv_pos = head;
        }

        s_uart3_tx_ring.remain_count += len;

        if(was_empty != 0U)
        {
            USART_ITConfig(USART3, USART_IT_TXE, ENABLE);
        }
    }

    NVIC_EnableIRQ(USART3_IRQn);
}

/*********************************************************************
 * @fn      UART3_TxIsrPop
 *
 * @brief   TXE ISR 调用：从 TX 队列弹出一字节写入 USART。
 *
 * @return  1 = 已发送一字节, 0 = 队列为空（TXE 已关闭）
 */
uint8_t UART3_TxIsrPop(void)
{
    if(s_uart3_tx_ring.remain_count == 0U)
    {
        USART_ITConfig(USART3, USART_IT_TXE, DISABLE);
        return 0;
    }

    USART_SendData(USART3, s_uart3_tx_ring.buffer[s_uart3_tx_ring.send_pos]);
    s_uart3_tx_ring.send_pos++;
    if(s_uart3_tx_ring.send_pos >= UART3_TX_RING_BUFFER_LEN)
    {
        s_uart3_tx_ring.send_pos = 0;
    }
    s_uart3_tx_ring.remain_count--;

    if(s_uart3_tx_ring.remain_count == 0U)
    {
        USART_ITConfig(USART3, USART_IT_TXE, DISABLE);
    }

    return 1;
}

/* ========================== UART6 环形缓冲区操作 ========================== */

/*********************************************************************
 * @fn      UART6_RxBufferPush
 *
 * @brief   向 UART6 环形缓冲区批量推送数据。
 *           空间不足时只写入能容纳的部分（静默截断）。
 *
 * @param   buffer - 源数据指针
 * @param   len    - 数据长度
 * @return  无
 */
void UART6_RxBufferPush(const uint8_t *buffer, uint16_t len)
{
    uint16_t buffer_remain_count = UART6_RING_BUFFER_LEN - s_uart6_ring_buffer.remain_count;

    if(buffer_remain_count < len)
    {
        len = buffer_remain_count;
    }

    if(len == 0)
    {
        return;
    }

    /* 判断是否需要环形折返 */
    if((UART6_RING_BUFFER_LEN - s_uart6_ring_buffer.recv_pos) >= len)
    {
        memcpy(&(s_uart6_ring_buffer.buffer[s_uart6_ring_buffer.recv_pos]), buffer, len);
        s_uart6_ring_buffer.recv_pos += len;
        if(s_uart6_ring_buffer.recv_pos >= UART6_RING_BUFFER_LEN)
        {
            s_uart6_ring_buffer.recv_pos = 0;
        }
    }
    else
    {
        uint16_t tail_size = UART6_RING_BUFFER_LEN - s_uart6_ring_buffer.recv_pos;
        uint16_t head_size = len - tail_size;

        memcpy(&(s_uart6_ring_buffer.buffer[s_uart6_ring_buffer.recv_pos]), buffer, tail_size);
        memcpy(s_uart6_ring_buffer.buffer, &(buffer[tail_size]), head_size);
        s_uart6_ring_buffer.recv_pos = head_size;
    }

    s_uart6_ring_buffer.remain_count += len;
}

/*********************************************************************
 * @fn      UART6_RxBufferPop
 *
 * @brief   从 UART6 环形缓冲区弹出一个字节。
 *
 * @return  弹出的字节
 */
static uint8_t UART6_RxBufferPop(void)
{
    uint8_t data = s_uart6_ring_buffer.buffer[s_uart6_ring_buffer.send_pos];

    s_uart6_ring_buffer.send_pos++;
    if(s_uart6_ring_buffer.send_pos >= UART6_RING_BUFFER_LEN)
    {
        s_uart6_ring_buffer.send_pos = 0;
    }

    s_uart6_ring_buffer.remain_count--;
    return data;
}

/* ========================== UART6 DMA 双缓冲操作 ========================== */

/*********************************************************************
 * @fn      UART6_DmaRxRestartWithNextBuffer
 *
 * @brief   重启 DMA 并切换到双缓冲区的另一侧（IDLE 中断时调用）。
 *           读取当前 DMA 剩余计数以确定已接收数据量，
 *           然后切换 DMA 到下一个缓冲区并重新启动。
 *
 * @param   rx_len     - [出参] 当前缓冲区的已接收字节数
 * @param   old_buffer - [出参] 切换前 DMA 正在使用的缓冲区索引
 * @return  无
 */
void UART6_DmaRxRestartWithNextBuffer(uint16_t *rx_len, uint8_t *old_buffer)
{
    *rx_len = UART6_RX_BUFFER_LEN - UART6_RX_DMA_CH->CNTR;
    *old_buffer = s_uart6_dma_ctrl.dma_use_buffer;
    s_uart6_dma_ctrl.dma_use_buffer = !(*old_buffer);

    DMA_Cmd(UART6_RX_DMA_CH, DISABLE);
    DMA_SetCurrDataCounter(UART6_RX_DMA_CH, UART6_RX_BUFFER_LEN);
    UART6_RX_DMA_CH->MADDR = (uint32_t)s_uart6_dma_ctrl.rx_buffer[s_uart6_dma_ctrl.dma_use_buffer];
    DMA_Cmd(UART6_RX_DMA_CH, ENABLE);
}

/* ========================== UART2 公开 API ========================== */

/*********************************************************************
 * @fn      UART2_Init
 *
 * @brief   初始化 UART2（电子负载仪通信）。
 *           PA2=TX, PA3=RX, 使用 RXNE 中断逐字节接收。
 *
 * @param   baudrate - 波特率
 * @return  无
 */
void UART2_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    USART_InitTypeDef USART_InitStructure = {0};
    NVIC_InitTypeDef NVIC_InitStructure = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    USART_InitStructure.USART_BaudRate = baudrate;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART2, &USART_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = USART2_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    USART_ITConfig(USART2, USART_IT_RXNE, ENABLE);
    /* TXE 中断由 TxPush 按需使能，此处不开启 */
    USART_Cmd(USART2, ENABLE);

    s_uart2_rx_ring.recv_pos = 0;
    s_uart2_rx_ring.send_pos = 0;
    s_uart2_rx_ring.remain_count = 0;
    s_uart2_tx_ring.recv_pos = 0;
    s_uart2_tx_ring.send_pos = 0;
    s_uart2_tx_ring.remain_count = 0;
    s_uart2_initialized = 1;
}

/*********************************************************************
 * @fn      UART2_SendBuffer
 *
 * @brief   通过 UART2 阻塞发送数据块。
 *           若未初始化则自动以默认波特率初始化。
 *
 * @param   data   - 要发送的数据指针
 * @param   length - 数据长度
 * @return  无
 */
void UART2_SendBuffer(const uint8_t *data, uint16_t length)
{
    if(s_uart2_initialized == 0)
    {
        UART2_Init(UART2_DEFAULT_BAUDRATE);
    }

    while(length--)
    {
        while(USART_GetFlagStatus(USART2, USART_FLAG_TXE) == RESET);
        USART_SendData(USART2, *data++);
    }

    while(USART_GetFlagStatus(USART2, USART_FLAG_TC) == RESET);
}

/*********************************************************************
 * @fn      UART2_RxAvailable
 *
 * @brief   查询 UART2 接收缓冲区中可读取的字节数。
 *
 * @return  可读取字节数
 */
uint16_t UART2_RxAvailable(void)
{
    return s_uart2_rx_ring.remain_count;
}

/*********************************************************************
 * @fn      UART2_Read
 *
 * @brief   从 UART2 环形缓冲区读取指定长度的数据。
 *           实际读取量不超过可用数据量。
 *
 * @param   buffer - 目标缓冲区
 * @param   length - 期望读取长度
 * @return  实际读取的字节数
 */
uint16_t UART2_Read(uint8_t *buffer, uint16_t length)
{
    uint16_t read_len = 0;

    while((read_len < length) && (s_uart2_rx_ring.remain_count > 0))
    {
        NVIC_DisableIRQ(USART2_IRQn);
        if(s_uart2_rx_ring.remain_count > 0)
        {
            buffer[read_len++] = UART2_RxBufferPop();
        }
        NVIC_EnableIRQ(USART2_IRQn);
    }

    return read_len;
}

/*********************************************************************
 * @fn      UART2_ReadByte
 *
 * @brief   从 UART2 环形缓冲区读取一个字节。
 *
 * @return  读取的字节（缓冲区空时返回 0）
 */
uint8_t UART2_ReadByte(void)
{
    uint8_t data = 0;

    NVIC_DisableIRQ(USART2_IRQn);
    if(s_uart2_rx_ring.remain_count > 0)
    {
        data = UART2_RxBufferPop();
    }
    NVIC_EnableIRQ(USART2_IRQn);

    return data;
}

/* ========================== UART3 公开 API ========================== */

/*********************************************************************
 * @fn      UART3_Init
 *
 * @brief   初始化 UART3（负载仪指令下发）。
 *           PB10=TX, PB11=RX, 使用 RXNE 中断逐字节接收。
 *
 * @param   baudrate - 波特率
 * @return  无
 */
void UART3_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    USART_InitTypeDef USART_InitStructure = {0};
    NVIC_InitTypeDef NVIC_InitStructure = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART3, ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_11;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    USART_InitStructure.USART_BaudRate = baudrate;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(USART3, &USART_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = USART3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 3;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    USART_ITConfig(USART3, USART_IT_RXNE, ENABLE);
    /* TXE 中断由 TxPush 按需使能，此处不开启 */
    USART_Cmd(USART3, ENABLE);

    s_uart3_rx_ring.recv_pos = 0;
    s_uart3_rx_ring.send_pos = 0;
    s_uart3_rx_ring.remain_count = 0;
    s_uart3_tx_ring.recv_pos = 0;
    s_uart3_tx_ring.send_pos = 0;
    s_uart3_tx_ring.remain_count = 0;
    s_uart3_initialized = 1;
}

/*********************************************************************
 * @fn      UART3_SendBuffer
 *
 * @brief   通过 UART3 阻塞发送数据块。
 *           若未初始化则自动以默认波特率初始化。
 *
 * @param   data   - 要发送的数据指针
 * @param   length - 数据长度
 * @return  无
 */
void UART3_SendBuffer(const uint8_t *data, uint16_t length)
{
    if(s_uart3_initialized == 0)
    {
        UART3_Init(UART3_DEFAULT_BAUDRATE);
    }

    while(length--)
    {
        while(USART_GetFlagStatus(USART3, USART_FLAG_TXE) == RESET);
        USART_SendData(USART3, *data++);
    }

    while(USART_GetFlagStatus(USART3, USART_FLAG_TC) == RESET);
}

/*********************************************************************
 * @fn      UART3_RxAvailable
 *
 * @brief   查询 UART3 接收缓冲区中可读取的字节数。
 *
 * @return  可读取字节数
 */
uint16_t UART3_RxAvailable(void)
{
    return s_uart3_rx_ring.remain_count;
}

/*********************************************************************
 * @fn      UART3_Read
 *
 * @brief   从 UART3 环形缓冲区读取指定长度的数据。
 *           实际读取量不超过可用数据量。
 *
 * @param   buffer - 目标缓冲区
 * @param   length - 期望读取长度
 * @return  实际读取的字节数
 */
uint16_t UART3_Read(uint8_t *buffer, uint16_t length)
{
    uint16_t read_len = 0;

    while((read_len < length) && (s_uart3_rx_ring.remain_count > 0))
    {
        NVIC_DisableIRQ(USART3_IRQn);
        if(s_uart3_rx_ring.remain_count > 0)
        {
            buffer[read_len++] = UART3_RxBufferPop();
        }
        NVIC_EnableIRQ(USART3_IRQn);
    }

    return read_len;
}

/*********************************************************************
 * @fn      UART3_ReadByte
 *
 * @brief   从 UART3 环形缓冲区读取一个字节。
 *
 * @return  读取的字节（缓冲区空时返回 0）
 */
uint8_t UART3_ReadByte(void)
{
    uint8_t data = 0;

    NVIC_DisableIRQ(USART3_IRQn);
    if(s_uart3_rx_ring.remain_count > 0)
    {
        data = UART3_RxBufferPop();
    }
    NVIC_EnableIRQ(USART3_IRQn);

    return data;
}

/* ========================== UART6 公开 API ========================== */

/*********************************************************************
 * @fn      UART6_Init
 *
 * @brief   初始化 UART6（串口屏通信）。
 *           PC0=TX, PC1=RX, 使用 IDLE 中断 + DMA 双缓冲模式接收。
 *           DMA 在 IDLE 检测或缓冲区满时自动切换。
 *
 * @param   baudrate - 波特率
 * @return  无
 */
void UART6_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    USART_InitTypeDef USART_InitStructure = {0};
    NVIC_InitTypeDef NVIC_InitStructure = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC , ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_UART6, ENABLE);

    // AFIO->PCFR2 &= (uint32_t)~AFIO_PCFR2_USART6_REMAP;  /* 使用默认引脚映射 */

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    USART_InitStructure.USART_BaudRate = baudrate;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(UART6, &USART_InitStructure);
    USART_ITConfig(UART6, USART_IT_IDLE, ENABLE);         /* 使能 IDLE 中断，用于帧边界检测 */

    NVIC_InitStructure.NVIC_IRQChannel = UART6_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    UART6_DMA_RX_Init();
    USART_Cmd(UART6, ENABLE);

}

/*********************************************************************
 * @fn      UART6_DMA_RX_Init
 *
 * @brief   初始化 UART6 接收 DMA（DMA2 通道7）。
 *           配置为外设到内存、字节传输、普通模式（非循环），
 *           使能传输完成中断以支持双缓冲切换。
 *
 * @return  无
 */
void UART6_DMA_RX_Init(void)
{
    DMA_InitTypeDef DMA_InitStructure = {0};
    NVIC_InitTypeDef NVIC_InitStructure = {0};

    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA2, ENABLE);

    s_uart6_dma_ctrl.dma_use_buffer = 0;

    DMA_DeInit(UART6_RX_DMA_CH);
    DMA_InitStructure.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    DMA_InitStructure.DMA_MemoryInc = DMA_MemoryInc_Enable;
    DMA_InitStructure.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
    DMA_InitStructure.DMA_MemoryDataSize = DMA_MemoryDataSize_Byte;
    DMA_InitStructure.DMA_Mode = DMA_Mode_Normal;               /* 单次传输，由软件重启实现双缓冲 */
    DMA_InitStructure.DMA_Priority = DMA_Priority_VeryHigh;
    DMA_InitStructure.DMA_M2M = DMA_M2M_Disable;
    DMA_InitStructure.DMA_PeripheralBaseAddr = (uint32_t)(&UART6->DATAR);
    DMA_InitStructure.DMA_MemoryBaseAddr = (uint32_t)s_uart6_dma_ctrl.rx_buffer[0];
    DMA_InitStructure.DMA_DIR = DMA_DIR_PeripheralSRC;
    DMA_InitStructure.DMA_BufferSize = UART6_RX_BUFFER_LEN;
    DMA_Init(UART6_RX_DMA_CH, &DMA_InitStructure);

    DMA_ITConfig(UART6_RX_DMA_CH, DMA_IT_TC, ENABLE);

    NVIC_InitStructure.NVIC_IRQChannel = DMA2_Channel7_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    DMA_Cmd(UART6_RX_DMA_CH, ENABLE);
    USART_DMACmd(UART6, USART_DMAReq_Rx, ENABLE);
}

/*********************************************************************
 * @fn      UART6_SendBuffer
 *
 * @brief   通过 UART6 阻塞发送数据块。
 *
 * @param   data   - 要发送的数据指针
 * @param   length - 数据长度
 * @return  无
 */
void UART6_SendBuffer(const uint8_t *data, uint16_t length)
{
    while(length--)
    {
        while(USART_GetFlagStatus(UART6, USART_FLAG_TXE) == RESET);
        USART_SendData(UART6, *data++);
    }

    while(USART_GetFlagStatus(UART6, USART_FLAG_TC) == RESET);
}

/*********************************************************************
 * @fn      UART6_RxAvailable
 *
 * @brief   查询 UART6 接收缓冲区中可读取的字节数。
 *
 * @return  可读取字节数
 */
uint16_t UART6_RxAvailable(void)
{
    return s_uart6_ring_buffer.remain_count;
}

/*********************************************************************
 * @fn      UART6_Read
 *
 * @brief   从 UART6 环形缓冲区读取指定长度的数据。
 *
 * @param   buffer - 目标缓冲区
 * @param   length - 期望读取长度
 * @return  实际读取的字节数
 */
uint16_t UART6_Read(uint8_t *buffer, uint16_t length)
{
    uint16_t read_len = 0;

    while((read_len < length) && (s_uart6_ring_buffer.remain_count > 0))
    {
        buffer[read_len++] = UART6_RxBufferPop();
    }

    return read_len;
}

/*********************************************************************
 * @fn      UART6_ReadByte
 *
 * @brief   从 UART6 环形缓冲区读取一个字节。
 *
 * @return  读取的字节（缓冲区空时返回 0）
 */
uint8_t UART6_ReadByte(void)
{
    if(s_uart6_ring_buffer.remain_count == 0)
    {
        return 0;
    }

    return UART6_RxBufferPop();
}

/* ========================== TJCScreen 适配接口 ========================== */

/*********************************************************************
 * @fn      TJCScreenUART6Init
 *
 * @brief   TJCScreen 串口屏适配层：初始化 UART6。
 *
 * @param   baudrate - 波特率
 * @return  无
 */
void TJCScreenUART6Init(uint32_t baudrate)
{
    UART6_Init(baudrate);
}

/*********************************************************************
 * @fn      TJCScreenUART6SendBuffer
 *
 * @brief   TJCScreen 串口屏适配层：发送数据。
 *
 * @param   data   - 数据指针
 * @param   length - 数据长度
 * @return  无
 */
void TJCScreenUART6SendBuffer(const uint8_t *data, uint16_t length)
{
    UART6_SendBuffer(data, length);
}
