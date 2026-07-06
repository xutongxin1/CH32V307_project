/********************************** (C) COPYRIGHT *******************************
* File Name          : main.c
* Author             : WCH
* Version            : V1.0.0
* Date               : 2021/06/06
* Description        : Main program body.
*********************************************************************************
* Copyright (c) 2021 Nanjing Qinheng Microelectronics Co., Ltd.
* Attention: This software (modified or not) and binary are used for 
* microcontroller manufactured by Nanjing Qinheng Microelectronics.
*******************************************************************************/

/*
 *@Note
 Incremental encoder routine:
 TIM3_CH1/PB4 and TIM3_CH2/PB5 are used as quadrature inputs.
 The program prints the accumulated angle and the angle within one turn.
*/

#include "debug.h"
#include "main.h"
#include "TJCScreen.h"
#include "load_meter.h"
#include "USB_Device/ch32v30x_usbfs_device.h"

/* Global typedef */

/* Global define */
#define DAC_OUT_MAX 99999U

/* Global Variable */
static volatile int32_t s_encoder_count_base = 0;
static const uint32_t s_dac_digit_step[gear_num] = {
    1U,
    10U,
    100U,
    1000U,
    10000U
};

void TIM3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

uint32_t DacOut_ApplyEncoderDelta(uint32_t dac_out,  uint32_t count_data,GearState gear_state)
{
    int64_t next_value = (int64_t)dac_out + (int64_t)count_data * (int64_t)s_dac_digit_step[gear_state];

    if(next_value < 0)
    {
        return 0;
    }

    if(next_value > DAC_OUT_MAX)
    {
        return DAC_OUT_MAX;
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
 * @brief   Initializes TIM3 encoder interface on PB4/PB5.
 *
 * @return  none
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
 * @fn      TIM3_IRQHandler
 *
 * @brief   Tracks TIM3 overflow/underflow while in encoder mode.
 *
 * @return  none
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
 * @fn      Encoder_GetCount
 *
 * @brief   Gets signed accumulated encoder count.
 *
 * @return  signed encoder count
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
 * @brief   Main program.
 *
 * @return  none
 */
int main(void)
{
    int32_t count;
    int32_t last_count;
    Knob_state knob_state = open;
    LoadMeterData load_meter = {0};
    uint8_t cdc_rx_buf[DEF_USBD_FS_PACK_SIZE];
    uint16_t cdc_rx_len;
    char load_report[128];
    int load_report_len;
	// USART_Printf_Init(115200);
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
	SystemCoreClockUpdate();
	Delay_Init();
	// SDI_Printf_Enable();
	printf("SystemClk:%d\r\n",SystemCoreClock);

    Encoder_TIM3_PB4PB5_Init();
    LoadMeter_Init();
    USBFS_CDC_Init();
    printf("USB CDC init\r\n");
    last_count = Encoder_GetCount();
    // Button key
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    RCC_APB2PeriphClockCmd (RCC_APB2Periph_GPIOB , ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPD;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init (GPIOB, &GPIO_InitStructure);
    int new_key = 0;
    int old_key = 0;
    GearState gear_state = gear1;
    uint32_t dac_out = 0;
    TJCScreenInit();
    
    printf("dac_out=%05lu digit=%d step=%lu\r\n",
           (unsigned long)dac_out,
           gear_state + 1,
           (unsigned long)s_dac_digit_step[gear_state]);
	while(1)
    {
        TJCSendValue("XT_CC_I",123);
        cdc_rx_len = USBFS_CDC_Read(cdc_rx_buf, sizeof(cdc_rx_buf));
        if(cdc_rx_len > 0U)
        {
            USBFS_CDC_Write(cdc_rx_buf, cdc_rx_len);
        }

        if(LoadMeter_Poll(&load_meter) != 0U)
        {
            load_report_len = snprintf(load_report,
                                       sizeof(load_report),
                                       "load[%s] info=%s I=%lu.%03luA V=%lu.%03luV P=%lu.%03luW\r\n",
                                       load_meter.chip_id,
                                       load_meter.info,
                                       (unsigned long)(load_meter.current_ma / 1000U),
                                       (unsigned long)(load_meter.current_ma % 1000U),
                                       (unsigned long)(load_meter.voltage_mv / 1000U),
                                       (unsigned long)(load_meter.voltage_mv % 1000U),
                                       (unsigned long)(load_meter.power_mw / 1000U),
                                       (unsigned long)(load_meter.power_mw % 1000U));
            if(load_report_len > 0)
            {
                if(load_report_len >= (int)sizeof(load_report))
                {
                    load_report_len = sizeof(load_report) - 1;
                }
                USBFS_CDC_Write((const uint8_t *)load_report, (uint16_t)load_report_len);
            }
        }

        if (knob_state == open)
        {
            count = Encoder_GetCount();
            if(count != last_count)
            {
                // dac_out = DacOut_ApplyEncoderDelta(dac_out, count_delta, gear_state);

                printf("count=%d dac_out=%d digit=%d step=%d\r\n",
                    count,dac_out,gear_state + 1,s_dac_digit_step[gear_state]);

                last_count = count;
            }
            new_key = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_3);
            if((old_key == 0) && (new_key == 1))
            {
                Delay_Ms(KEY_DEBOUNCE_MS);
                if(GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_3) == 1)
                {
                    gear_state = (GearState)((gear_state + 1) % gear_num);
                    printf("digit:%d step:%lu dac_out=%05lu\r\n",
                        gear_state + 1,
                        (unsigned long)s_dac_digit_step[gear_state],
                        (unsigned long)dac_out);
                }
            }
            old_key = new_key;
            Delay_Ms(ENCODER_SAMPLE_MS);
        }
	}
}

