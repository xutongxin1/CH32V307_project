#ifndef __UART_H
#define __UART_H

#include "debug.h"

#ifndef UART6_DEFAULT_BAUDRATE
#define UART6_DEFAULT_BAUDRATE    115200U
#endif

#ifndef UART6_RX_BUFFER_LEN
#define UART6_RX_BUFFER_LEN       128U
#endif

#ifndef UART6_RING_BUFFER_LEN
#define UART6_RING_BUFFER_LEN     1024U
#endif

#ifndef UART2_DEFAULT_BAUDRATE
#define UART2_DEFAULT_BAUDRATE    115200U
#endif

#ifndef UART2_RING_BUFFER_LEN
#define UART2_RING_BUFFER_LEN     512U
#endif

void UART2_Init(uint32_t baudrate);
void UART2_SendBuffer(const uint8_t *data, uint16_t length);
uint16_t UART2_RxAvailable(void);
uint16_t UART2_Read(uint8_t *buffer, uint16_t length);
uint8_t UART2_ReadByte(void);

void UART6_Init(uint32_t baudrate);
void UART6_DMA_RX_Init(void);
void UART6_SendBuffer(const uint8_t *data, uint16_t length);
uint16_t UART6_RxAvailable(void);
uint16_t UART6_Read(uint8_t *buffer, uint16_t length);
uint8_t UART6_ReadByte(void);

void TJCScreenUART6Init(uint32_t baudrate);
void TJCScreenUART6SendBuffer(const uint8_t *data, uint16_t length);

#endif
