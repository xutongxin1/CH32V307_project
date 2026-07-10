/********************************** (C) COPYRIGHT *******************************
* 文件名     : main.c
* 作者       : WCH
* 版本       : V1.0.0
* 日期       : 2024/03/06
* 描述       : 主程序入口，包含编码器、负载仪、USB CDC、串口屏功能。
*              整理后的代码：中断处理函数已移至 ch32v30x_it.c。
*********************************************************************************
* Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
* Attention: This software (modified or not) and binary are used for
* microcontroller manufactured by Nanjing Qinheng Microelectronics.
*******************************************************************************/

/*
 * @Note
 * 增量编码器例程：
 * 使用 TIM3_CH1/PB4 和 TIM3_CH2/PB5 作为正交编码器输入。
 * 当前程序包含编码器计数、电子负载仪（UART2）、USB CDC 透传、
 * 以及 TJCScreen 串口屏（UART6）功能。
 */

#include "debug.h"
#include "main.h"
#include "TJCScreen.h"
#include "load_meter.h"
#include "uart.h"
#include "USB_Device/ch32v30x_usbfs_device.h"

/* 全局类型定义 */

/* 全局宏定义 */
#define CURRENT_MAX_CA 9999U                   /* 恒流设定最大值：99.99A（单位0.01A） */

/* 全局变量 */
volatile int32_t s_encoder_count_base = 0;
static const uint32_t s_current_digit_step[gear_num] = {
    1000U,   /* gear1: 十位（步进 10.00A） */
    100U,    /* gear2: 个位（步进 1.00A）  */
    10U,     /* gear3: 十分位（步进 0.10A）*/
    1U       /* gear4: 百分位（步进 0.01A）*/
};

/*********************************************************************
 * @fn      Current_ApplyEncoderDelta
 *
 * @brief   根据编码器增量更新恒流设定值（单位 0.01A）。
 *
 * @param   current_ca - 当前恒流设定值（0.01A 单位）
 * @param   count_delta - 编码器计数增量（带符号）
 * @param   gear_state  - 当前档位（决定步进量级）
 * @return  更新并限幅后的恒流设定值
 */
uint32_t Current_ApplyEncoderDelta(uint32_t current_ca, int32_t count_delta, GearState gear_state)
{
    int64_t next_value = (int64_t)current_ca + (int64_t)count_delta * (int64_t)s_current_digit_step[gear_state];

    if(next_value < 0)
    {
        return 0;
    }

    if(next_value > CURRENT_MAX_CA)
    {
        return CURRENT_MAX_CA;
    }

    return (uint32_t)next_value;
}

void Encoder_ConfigPinRemap(void)
{
    uint32_t pcfr1 = AFIO->PCFR1;

    pcfr1 &= (uint32_t)~(AFIO_PCFR1_TIM3_REMAP | AFIO_PCFR1_SWJ_CFG);
    pcfr1 |= AFIO_PCFR1_TIM3_REMAP_PARTIALREMAP | AFIO_PCFR1_SWJ_CFG_JTAGDISABLE;
    AFIO->PCFR1 = pcfr1;
}

/*********************************************************************
 * @fn      Encoder_TIM3_PB4PB5_Init
 *
 * @brief   初始化 TIM3 编码器接口（PB4/PB5 引脚）。
 *           TIM3 工作于编码器模式，使用 TI1+TI2 双边沿计数，
 *           使能 Update 中断用于跟踪溢出/下溢。
 *
 * @return  无
 */
void Encoder_TIM3_PB4PB5_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    TIM_TimeBaseInitTypeDef TIM_TimeBaseStructure;
    TIM_ICInitTypeDef TIM_ICInitStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    Encoder_ConfigPinRemap();

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_4 | GPIO_Pin_5;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOB, &GPIO_InitStructure);

    TIM_TimeBaseStructInit(&TIM_TimeBaseStructure);
    TIM_TimeBaseStructure.TIM_Prescaler = 0;
    TIM_TimeBaseStructure.TIM_Period = ENCODER_TIMER_PERIOD;
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM3, &TIM_TimeBaseStructure);

    TIM_EncoderInterfaceConfig(TIM3,
                               TIM_EncoderMode_TI12,
                               TIM_ICPolarity_Rising,
                               TIM_ICPolarity_Rising);

    TIM_ICStructInit(&TIM_ICInitStructure);
    TIM_ICInitStructure.TIM_ICFilter = ENCODER_IC_FILTER;
    TIM_ICInitStructure.TIM_Channel = TIM_Channel_1;
    TIM_ICInit(TIM3, &TIM_ICInitStructure);
    TIM_ICInitStructure.TIM_Channel = TIM_Channel_2;
    TIM_ICInit(TIM3, &TIM_ICInitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = TIM3_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    s_encoder_count_base = 0;
    TIM_ClearFlag(TIM3, TIM_FLAG_Update);
    TIM_ITConfig(TIM3, TIM_IT_Update, ENABLE);
    TIM_SetCounter(TIM3, 0);
    TIM_Cmd(TIM3, ENABLE);
}

/*********************************************************************
 * @fn      Encoder_GetCount
 *
 * @brief   获取编码器累计计数值（带符号）。
 *           原子读取 CNT 和溢出基数，组合为完整的有符号计数值。
 *
 * @return  有符号编码器累计计数值
 */
int32_t Encoder_GetCount(void)
{
    int32_t base;
    uint16_t count;

    NVIC_DisableIRQ(TIM3_IRQn);
    base = s_encoder_count_base;
    count = TIM3->CNT;

    if((TIM3->INTFR & TIM_FLAG_Update) != RESET)
    {
        if(count < ENCODER_TIMER_HALF_PERIOD)
        {
            base += (ENCODER_TIMER_PERIOD + 1);
        }
        else
        {
            base -= (ENCODER_TIMER_PERIOD + 1);
        }
    }

    NVIC_EnableIRQ(TIM3_IRQn);

    return (base + count)/2;
}



/*********************************************************************
 * @fn      main
 *
 * @brief   主程序入口。
 *           初始化编码器、电子负载仪、USB CDC 和串口屏后，
 *           进入主循环处理编码器档位切换、负载数据上报和 CDC 透传。
 *
 * @return  无
 */
int main(void)
{
    int32_t count;
    int32_t last_count;
    Knob_state knob_state = open;
    LoadMeterData load_meter = {0};
    uint8_t cdc_rx_buf[DEF_USBD_FS_PACK_SIZE];
    uint16_t cdc_rx_len;
    uint8_t uart3_rx_buf[DEF_USBD_FS_PACK_SIZE];
    uint16_t uart3_rx_len;
    uint8_t uart2_rx_buf[DEF_USBD_FS_PACK_SIZE];
    uint16_t uart2_rx_len;
    char cmd101_buf[128];
    uint32_t current_ma;
    /* CDC 101 帧解析器状态（处理分片到达） */
    char cdc_frame_buf[256];
    uint16_t cdc_frame_len;
    uint8_t cdc_frame_prev;
	// USART_Printf_Init(115200);
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
	SystemCoreClockUpdate();
	Delay_Init();
    #ifdef SDI_PR_OPEN
	SDI_Printf_Enable();
    #endif
	printf("SystemClk:%d\r\n",SystemCoreClock);

    Encoder_TIM3_PB4PB5_Init();
    LoadMeter_Init();
    UART3_Init(115200);
    printf("UART3 init\r\n");
    USBFS_CDC_Init();
    printf("USB CDC init\r\n");
    last_count = Encoder_GetCount();
    // 按键 GPIO 初始化
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    RCC_APB2PeriphClockCmd (RCC_APB2Periph_GPIOB , ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init (GPIOB, &GPIO_InitStructure);
    int new_key = 0;
    int old_key = 0;
    GearState gear_state = gear2;
    uint32_t current_ca = 100;                 /* 默认上电恒流 1.00A（单位 0.01A）    */
    TJCScreenInit();
    TJCSendValue("XT_CC_Ctrl", (int)current_ca);
    TJCSendValue("XT_CC_CBit", gear_state + 1);
    printf("Iset=%lu.%02luA gear=%d step=%lu.%02luA\r\n",
           (unsigned long)(current_ca / 100U),
           (unsigned long)(current_ca % 100U),
           gear_state + 1,
           (unsigned long)(s_current_digit_step[gear_state] / 100U),
           (unsigned long)(s_current_digit_step[gear_state] % 100U));
	while(1)
    {
        
        // CDC → UART3: 非阻塞转发，同时解析 101 帧更新本地电流设定
        cdc_rx_len = USBFS_CDC_Read(cdc_rx_buf, sizeof(cdc_rx_buf));
        if(cdc_rx_len > 0U)
        {
            uint16_t i;
            UART3_TxPush(cdc_rx_buf, cdc_rx_len);

            /* 将 CDC 数据喂入本地帧解析器，检测 101 指令 */
            for(i = 0; i < cdc_rx_len; i++)
            {
                uint8_t b = cdc_rx_buf[i];

                if(b == '<')
                {
                    cdc_frame_len = 0;
                    cdc_frame_buf[cdc_frame_len++] = (char)b;
                    cdc_frame_prev = b;
                }
                else if((cdc_frame_len > 0U) && (cdc_frame_len < sizeof(cdc_frame_buf) - 1U))
                {
                    /* \r\n 结尾 → 帧完整 */
                    if((b == '\n') && (cdc_frame_prev == '\r'))
                    {
                        cdc_frame_buf[cdc_frame_len - 1U] = '\0';  /* 去掉尾部 \r */
                        cdc_frame_len = 0;

                        /* 检查是否为 101 功率指令 */
                        if(strstr(cdc_frame_buf, ",101>") != 0)
                        {
                            const char *i_key = strstr(cdc_frame_buf, "\"I\":\"");
                            if(i_key != 0)
                            {
                                uint32_t new_i_ma = 0;
                                const char *val = i_key + 5;  /* 跳过 "I":" */
                                while((*val >= '0') && (*val <= '9'))
                                {
                                    new_i_ma = (new_i_ma * 10U) + (uint32_t)(*val - '0');
                                    val++;
                                }
                                if(new_i_ma > 0U)
                                {
                                    /* I 单位 mA → current_ca 单位 0.01A */
                                    current_ca = (new_i_ma + 5U) / 10U;
                                    if(current_ca > CURRENT_MAX_CA)
                                    {
                                        current_ca = CURRENT_MAX_CA;
                                    }
                                    TJCSendValue("XT_CC_Ctrl", (int)current_ca);
                                    printf("CDC101: Iset=%lu.%02luA\r\n",
                                           (unsigned long)(current_ca / 100U),
                                           (unsigned long)(current_ca % 100U));
                                }
                            }
                        }
                    }
                    else if(b != '\r')
                    {
                        cdc_frame_buf[cdc_frame_len++] = (char)b;
                        cdc_frame_prev = b;
                    }
                    else
                    {
                        cdc_frame_buf[cdc_frame_len++] = (char)b;
                        cdc_frame_prev = b;
                    }
                }
                else
                {
                    /* 缓冲区满或未在接收状态，丢弃并等待下一个 '<' */
                    cdc_frame_len = 0;
                }
            }
        }

        // UART3 → CDC: 将负载仪的应答原封不动回传至 USB CDC
        uart3_rx_len = UART3_Read(uart3_rx_buf, sizeof(uart3_rx_buf));
        if(uart3_rx_len > 0U)
        {
            USBFS_CDC_Write(uart3_rx_buf, uart3_rx_len);
        }

        // UART2: 仅做 LoadMeter 解析，不向 CDC 转发（含 200/202/203 等指令帧）
        uart2_rx_len = UART2_Read(uart2_rx_buf, sizeof(uart2_rx_buf));
        if(uart2_rx_len > 0U)
        {
            printf("UART2[%u]: %.*s\r\n", uart2_rx_len, uart2_rx_len, uart2_rx_buf);
            // USBFS_CDC_Write(uart2_rx_buf, uart2_rx_len);  // 暂时关闭 UART2→CDC 转发

            // 喂入 LoadMeter 解析器（仅 203 帧会被解析为结构化数据）
            if(LoadMeter_Feed(uart2_rx_buf, uart2_rx_len) != 0U)
            {
                LoadMeter_GetLatest(&load_meter);
                // 发送到 TJC 屏幕（单位：mA, mV, mW）
                TJCSendValue("XT_CC_I", (int)load_meter.current_ma);
                TJCSendValue("XT_CC_U", (int)load_meter.voltage_mv);
                TJCSendValue("XT_CC_P", (int)((load_meter.power_mw + 5U) / 10U));
            }
        }

        if (knob_state == open)
        {
            count = Encoder_GetCount();
            if(count != last_count)
            {
                int32_t count_delta = count - last_count;
                current_ca = Current_ApplyEncoderDelta(current_ca, count_delta, gear_state);
                TJCSendValue("XT_CC_Ctrl", (int)current_ca);

                // 发送 101 功率指令到 UART2 负载仪（恒流模式, V=0）
                if(load_meter.chip_id[0] != '\0')
                {
                    current_ma = (uint32_t)current_ca * 10U;
                    int cmd101_len = snprintf(cmd101_buf, sizeof(cmd101_buf),
                                              "<%s,101>{\"I\":\"%lu\",\"V\":\"0\"}\r\n",
                                              load_meter.chip_id,
                                              (unsigned long)current_ma);
                    if((cmd101_len > 0) && (cmd101_len < (int)sizeof(cmd101_buf)))
                    {
                        UART2_TxPush((const uint8_t *)cmd101_buf, (uint16_t)cmd101_len);
                    }
                }

                printf("Iset=%lu.%02luA gear=%d step=%lu.%02luA\r\n",
                       (unsigned long)(current_ca / 100U),
                       (unsigned long)(current_ca % 100U),
                       gear_state + 1,
                       (unsigned long)(s_current_digit_step[gear_state] / 100U),
                       (unsigned long)(s_current_digit_step[gear_state] % 100U));

                last_count = count;
            }
            new_key = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_3);
            if((old_key == 0) && (new_key == 1))
            {
                Delay_Ms(KEY_DEBOUNCE_MS);
                if(GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_3) == 1)
                {
                    gear_state = (GearState)((gear_state + 1) % gear_num);
                    TJCSendValue("XT_CC_CBit", gear_state + 1);
                    printf("Iset=%lu.%02luA gear=%d step=%lu.%02luA\r\n",
                           (unsigned long)(current_ca / 100U),
                           (unsigned long)(current_ca % 100U),
                           gear_state + 1,
                           (unsigned long)(s_current_digit_step[gear_state] / 100U),
                           (unsigned long)(s_current_digit_step[gear_state] % 100U));
                }
            }
            old_key = new_key;
            Delay_Ms(ENCODER_SAMPLE_MS);
        }
	}
}

