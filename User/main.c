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


/* Global typedef */

/* Global define */

/* Global Variable */
static volatile int32_t s_encoder_count_base = 0;
void TIM3_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

static void Encoder_ConfigPinRemap(void)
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
    int32_t last_count = 0x7FFFFFFF;
	// USART_Printf_Init(115200);
	NVIC_PriorityGroupConfig(NVIC_PriorityGroup_2);
	SystemCoreClockUpdate();
	Delay_Init();
	SDI_Printf_Enable();
	printf("SystemClk:%d\r\n",SystemCoreClock);
	// printf( "ChipID:%08x\r\n", DBGMCU_GetCHIPID() );
	// printf("PB4/PB5 incremental encoder test\r\n");
    // printf("Counts per revolution:%d\r\n", ENCODER_COUNTS_PER_REV);

    Encoder_TIM3_PB4PB5_Init();
    //ÐýÅ¥°´Å¥
    GPIO_InitTypeDef GPIO_InitStructure = {0};
    RCC_APB2PeriphClockCmd (RCC_APB2Periph_GPIOB , ENABLE);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init (GPIOB, &GPIO_InitStructure);
    int new_key = 0;
    int old_key = 0;
    GearState gear_state = gear1;
	while(1)
    {
        count = Encoder_GetCount();
        if(count != last_count)
        {

            printf("count=%ld ", (long)count);
            printf(" ");
            printf("\r\n");

            last_count = count;
        }
        new_key = GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_3);
        if((old_key == 0) && (new_key == 1))
        {
            Delay_Ms(KEY_DEBOUNCE_MS);
            if(GPIO_ReadInputDataBit(GPIOB, GPIO_Pin_3) == 1)
            {
                gear_state = (GearState)((gear_state + 1) % gear_num);
                printf("gear:%d\r\n", gear_state + 1);
            }
        }
        old_key = new_key;
        Delay_Ms(ENCODER_SAMPLE_MS);
	}
}

