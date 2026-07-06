#include "debug.h"
#include "uart.h"
#include <string.h>

void USART2_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void UART6_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void DMA2_Channel7_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

#define UART6_RX_DMA_CH     DMA2_Channel7
#define UART6_RX_DMA_TC_IT  DMA2_IT_TC7

typedef struct
{
    volatile uint8_t dma_use_buffer;
    uint8_t rx_buffer[2][UART6_RX_BUFFER_LEN];
} UART6_DMA_CTRL_T;

typedef struct
{
    uint8_t buffer[UART6_RING_BUFFER_LEN];
    volatile uint16_t recv_pos;
    volatile uint16_t send_pos;
    volatile uint16_t remain_count;
} UART6_RING_BUFFER_T;

typedef struct
{
    uint8_t buffer[UART2_RING_BUFFER_LEN];
    volatile uint16_t recv_pos;
    volatile uint16_t send_pos;
    volatile uint16_t remain_count;
} UART2_RING_BUFFER_T;

static volatile uint8_t s_uart2_initialized = 0;
static UART2_RING_BUFFER_T s_uart2_ring_buffer = {{0}, 0, 0, 0};
static volatile uint8_t s_uart6_initialized = 0;
static UART6_DMA_CTRL_T s_uart6_dma_ctrl = {0};
static UART6_RING_BUFFER_T s_uart6_ring_buffer = {{0}, 0, 0, 0};

static void UART2_RxBufferPush(uint8_t data)
{
    if(s_uart2_ring_buffer.remain_count >= UART2_RING_BUFFER_LEN)
    {
        return;
    }

    s_uart2_ring_buffer.buffer[s_uart2_ring_buffer.recv_pos] = data;
    s_uart2_ring_buffer.recv_pos++;
    if(s_uart2_ring_buffer.recv_pos >= UART2_RING_BUFFER_LEN)
    {
        s_uart2_ring_buffer.recv_pos = 0;
    }

    s_uart2_ring_buffer.remain_count++;
}

static uint8_t UART2_RxBufferPop(void)
{
    uint8_t data = s_uart2_ring_buffer.buffer[s_uart2_ring_buffer.send_pos];

    s_uart2_ring_buffer.send_pos++;
    if(s_uart2_ring_buffer.send_pos >= UART2_RING_BUFFER_LEN)
    {
        s_uart2_ring_buffer.send_pos = 0;
    }

    s_uart2_ring_buffer.remain_count--;
    return data;
}

static void UART6_RxBufferPush(const uint8_t *buffer, uint16_t len)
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

static void UART6_DmaRxRestartWithNextBuffer(uint16_t *rx_len, uint8_t *old_buffer)
{
    *rx_len = UART6_RX_BUFFER_LEN - UART6_RX_DMA_CH->CNTR;
    *old_buffer = s_uart6_dma_ctrl.dma_use_buffer;
    s_uart6_dma_ctrl.dma_use_buffer = !(*old_buffer);

    DMA_Cmd(UART6_RX_DMA_CH, DISABLE);
    DMA_SetCurrDataCounter(UART6_RX_DMA_CH, UART6_RX_BUFFER_LEN);
    UART6_RX_DMA_CH->MADDR = (uint32_t)s_uart6_dma_ctrl.rx_buffer[s_uart6_dma_ctrl.dma_use_buffer];
    DMA_Cmd(UART6_RX_DMA_CH, ENABLE);
}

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
    USART_Cmd(USART2, ENABLE);

    s_uart2_ring_buffer.recv_pos = 0;
    s_uart2_ring_buffer.send_pos = 0;
    s_uart2_ring_buffer.remain_count = 0;
    s_uart2_initialized = 1;
}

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

uint16_t UART2_RxAvailable(void)
{
    return s_uart2_ring_buffer.remain_count;
}

uint16_t UART2_Read(uint8_t *buffer, uint16_t length)
{
    uint16_t read_len = 0;

    while((read_len < length) && (s_uart2_ring_buffer.remain_count > 0))
    {
        NVIC_DisableIRQ(USART2_IRQn);
        if(s_uart2_ring_buffer.remain_count > 0)
        {
            buffer[read_len++] = UART2_RxBufferPop();
        }
        NVIC_EnableIRQ(USART2_IRQn);
    }

    return read_len;
}

uint8_t UART2_ReadByte(void)
{
    uint8_t data = 0;

    NVIC_DisableIRQ(USART2_IRQn);
    if(s_uart2_ring_buffer.remain_count > 0)
    {
        data = UART2_RxBufferPop();
    }
    NVIC_EnableIRQ(USART2_IRQn);

    return data;
}

void UART6_Init(uint32_t baudrate)
{
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    USART_InitTypeDef USART_InitStructure = {0};
    NVIC_InitTypeDef NVIC_InitStructure = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_UART6, ENABLE);

    AFIO->PCFR2 &= (uint32_t)~AFIO_PCFR2_USART6_REMAP;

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
    USART_ITConfig(UART6, USART_IT_IDLE, ENABLE);

    NVIC_InitStructure.NVIC_IRQChannel = UART6_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    UART6_DMA_RX_Init();
    USART_Cmd(UART6, ENABLE);

    s_uart6_initialized = 1;
}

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
    DMA_InitStructure.DMA_Mode = DMA_Mode_Normal;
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

void UART6_SendBuffer(const uint8_t *data, uint16_t length)
{
    if(s_uart6_initialized == 0)
    {
        UART6_Init(UART6_DEFAULT_BAUDRATE);
    }

    while(length--)
    {
        while(USART_GetFlagStatus(UART6, USART_FLAG_TXE) == RESET);
        USART_SendData(UART6, *data++);
    }

    while(USART_GetFlagStatus(UART6, USART_FLAG_TC) == RESET);
}

uint16_t UART6_RxAvailable(void)
{
    return s_uart6_ring_buffer.remain_count;
}

uint16_t UART6_Read(uint8_t *buffer, uint16_t length)
{
    uint16_t read_len = 0;

    while((read_len < length) && (s_uart6_ring_buffer.remain_count > 0))
    {
        buffer[read_len++] = UART6_RxBufferPop();
    }

    return read_len;
}

uint8_t UART6_ReadByte(void)
{
    if(s_uart6_ring_buffer.remain_count == 0)
    {
        return 0;
    }

    return UART6_RxBufferPop();
}

void TJCScreenUART6Init(uint32_t baudrate)
{
    UART6_Init(baudrate);
}

void TJCScreenUART6SendBuffer(const uint8_t *data, uint16_t length)
{
    UART6_SendBuffer(data, length);
}

void USART2_IRQHandler(void)
{
    if(USART_GetITStatus(USART2, USART_IT_RXNE) != RESET)
    {
        UART2_RxBufferPush((uint8_t)USART_ReceiveData(USART2));
    }

    if(USART_GetFlagStatus(USART2, USART_FLAG_ORE) != RESET)
    {
        USART_ReceiveData(USART2);
    }
}

void UART6_IRQHandler(void)
{
    if(USART_GetITStatus(UART6, USART_IT_IDLE) != RESET)
    {
        uint16_t rx_len = 0;
        uint8_t old_buffer = 0;

        UART6_DmaRxRestartWithNextBuffer(&rx_len, &old_buffer);
        USART_ReceiveData(UART6);
        UART6_RxBufferPush(s_uart6_dma_ctrl.rx_buffer[old_buffer], rx_len);
    }
}

void DMA2_Channel7_IRQHandler(void)
{
    if(DMA_GetITStatus(UART6_RX_DMA_TC_IT) != RESET)
    {
        uint16_t rx_len = UART6_RX_BUFFER_LEN;
        uint8_t old_buffer = s_uart6_dma_ctrl.dma_use_buffer;

        s_uart6_dma_ctrl.dma_use_buffer = !old_buffer;
        DMA_Cmd(UART6_RX_DMA_CH, DISABLE);
        DMA_SetCurrDataCounter(UART6_RX_DMA_CH, UART6_RX_BUFFER_LEN);
        UART6_RX_DMA_CH->MADDR = (uint32_t)s_uart6_dma_ctrl.rx_buffer[s_uart6_dma_ctrl.dma_use_buffer];
        DMA_Cmd(UART6_RX_DMA_CH, ENABLE);

        UART6_RxBufferPush(s_uart6_dma_ctrl.rx_buffer[old_buffer], rx_len);
        DMA_ClearITPendingBit(UART6_RX_DMA_TC_IT);
    }
}
