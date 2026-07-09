/********************************** (C) COPYRIGHT *******************************
* 文件名     : ch32v30x_it.c
* 作者       : WCH
* 版本       : V1.0.0
* 日期       : 2024/03/06
* 描述       : 中断服务函数集中定义。
*              所有外设中断处理函数（TIM3、USART2、UART6、DMA2_Channel7、
*              USBFS）以及系统异常处理函数（NMI、HardFault）均在此文件中。
*              注意：所有 IRQ 处理函数的前向声明必须带
*              __attribute__((interrupt("WCH-Interrupt-fast")))，
*              函数定义体不带该属性。
*********************************************************************************
* Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
* Attention: This software (modified or not) and binary are used for
* microcontroller manufactured by Nanjing Qinheng Microelectronics.
*******************************************************************************/
#include "ch32v30x_it.h"
#include "main.h"
#include "uart.h"
#include "USB_Device/ch32v30x_usbfs_device.h"

/* ========================== IRQ 处理函数前向声明 ========================== */
/* 以下声明必须带有 WCH-Interrupt-fast 属性，以生成正确的硬件压栈/出栈代码  */

void NMI_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void HardFault_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void TIM3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void USART2_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void USART3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void UART6_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void DMA2_Channel7_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void USBFS_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

/* ========================== 系统异常处理函数 ========================== */

/*********************************************************************
 * @fn      NMI_Handler
 *
 * @brief   NMI 不可屏蔽中断处理。
 *           正常情况下不应触发，进入后死循环等待看门狗复位。
 *
 * @return  无
 */
void NMI_Handler(void)
{
  while (1)
  {
  }
}

/*********************************************************************
 * @fn      HardFault_Handler
 *
 * @brief   HardFault 硬件错误异常处理。
 *           触发后执行 NVIC 系统复位，尝试恢复运行。
 *
 * @return  无
 */
void HardFault_Handler(void)
{
  NVIC_SystemReset();
  while (1)
  {
  }
}

/* ========================== 外设中断处理函数 ========================== */

/*********************************************************************
 * @fn      TIM3_IRQHandler
 *
 * @brief   TIM3 编码器溢出/下溢跟踪。
 *           在编码器模式下，通过 Update 中断累计完整的 32 位有符号计数值。
 *           若 CNT < 半周期 → 正向溢出（+65536）；
 *           若 CNT >= 半周期 → 反向溢出（-65536）。
 *
 * @return  无
 */
void TIM3_IRQHandler(void)
{
    uint16_t count;

    if(TIM_GetITStatus(TIM3, TIM_IT_Update) != RESET)
    {
        count = TIM3->CNT;
        if(count < ENCODER_TIMER_HALF_PERIOD)
        {
            s_encoder_count_base += (ENCODER_TIMER_PERIOD + 1);
        }
        else
        {
            s_encoder_count_base -= (ENCODER_TIMER_PERIOD + 1);
        }

        TIM_ClearITPendingBit(TIM3, TIM_IT_Update);
    }
}

/*********************************************************************
 * @fn      USART2_IRQHandler
 *
 * @brief   USART2 全局中断处理（负载仪通信）。
 *           接收字节通过 RXNE 中断逐字节推入环形缓冲区，
 *           同时清除 ORE 溢出标志位防止数据丢失。
 *
 * @return  无
 */
void USART2_IRQHandler(void)
{
    if(USART_GetITStatus(USART2, USART_IT_RXNE) != RESET)
    {
        UART2_RxBufferPush((uint8_t)USART_ReceiveData(USART2));
    }

    if(USART_GetITStatus(USART2, USART_IT_TXE) != RESET)
    {
        UART2_TxIsrPop();
    }

    if(USART_GetFlagStatus(USART2, USART_FLAG_ORE) != RESET)
    {
        USART_ReceiveData(USART2);
    }
}

/*********************************************************************
 * @fn      USART3_IRQHandler
 *
 * @brief   USART3 全局中断处理（负载仪指令下发）。
 *           接收字节通过 RXNE 中断逐字节推入环形缓冲区，
 *           同时清除 ORE 溢出标志位防止数据丢失。
 *
 * @return  无
 */
void USART3_IRQHandler(void)
{
    if(USART_GetITStatus(USART3, USART_IT_RXNE) != RESET)
    {
        UART3_RxBufferPush((uint8_t)USART_ReceiveData(USART3));
    }

    if(USART_GetITStatus(USART3, USART_IT_TXE) != RESET)
    {
        UART3_TxIsrPop();
    }

    if(USART_GetFlagStatus(USART3, USART_FLAG_ORE) != RESET)
    {
        USART_ReceiveData(USART3);
    }
}

/*********************************************************************
 * @fn      UART6_IRQHandler
 *
 * @brief   UART6 空闲中断处理（串口屏通信）。
 *           检测到 IDLE 线路空闲后，重启 DMA 并切换缓冲区，
 *           将已完成的数据推入环形缓冲区供应用层消费。
 *
 * @return  无
 */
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

/*********************************************************************
 * @fn      DMA2_Channel7_IRQHandler
 *
 * @brief   DMA2 通道7 传输完成中断（UART6 接收 DMA）。
 *           当 DMA 缓冲区填满时触发，自动切换到双缓冲区的另一侧，
 *           将已满的缓冲区数据推入环形缓冲区后重新启动 DMA。
 *
 * @return  无
 */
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

/*********************************************************************
 * @fn      USBFS_IRQHandler
 *
 * @brief   USB 全速设备全局中断处理。
 *           处理 USB 总线复位、挂起/唤醒、传输完成（IN/OUT/SETUP 令牌）。
 *           - EP0：控制传输（USBFS_CtrlIn / USBFS_CtrlOut / USBFS_Setup）
 *           - EP1：IN 端点（总线忙状态解除）
 *           - EP2：OUT 端点（CDC 数据接收 → USBFS_CDC_RxPush）
 *           - EP3：IN 端点（CDC 数据发送 → USBFS_CDC_TxStartNextPacket）
 *
 * @return  无
 */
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
