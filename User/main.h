#ifndef __MAIN_H
#define __MAIN_H

/* ========================== 编码器参数 ========================== */
#define ENCODER_LINES_PER_REV      15        /* 每转线数                             */
#define ENCODER_COUNTS_PER_REV     (ENCODER_LINES_PER_REV * 4)  /* 4倍频后每转计数 */
#define ENCODER_TIMER_PERIOD       0xFFFF    /* TIM3 自动重载值（最大量程）          */
#define ENCODER_TIMER_HALF_PERIOD  0x8000    /* 半周期（用于方向判断）               */
#define ENCODER_IC_FILTER          10        /* 输入捕获滤波系数                     */
#define ENCODER_SAMPLE_MS          20        /* 编码器采样周期（ms）                 */

/* ========================== 按键/档位参数 ========================== */
#define gear_num 5                            /* 档位数量                             */
#define KEY_DEBOUNCE_MS            20         /* 按键消抖延时（ms）                   */

/* ========================== 全局变量声明 ========================== */
extern volatile int32_t s_encoder_count_base; /* 编码器溢出累计基数（ch32v30x_it.c 中使用） */

/* ========================== 类型定义 ========================== */
typedef enum
{
    gear1 = 0,
    gear2,
    gear3,
    gear4,
    gear5
} GearState;                                   /* 编码器档位（步进量级）               */

typedef enum
{
    open = 0,
    close
} Knob_state;                                  /* 旋钮开关状态                        */

#endif
