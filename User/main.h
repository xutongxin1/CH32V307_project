#ifndef __MAIN_H
#define __MAIN_H

#define ENCODER_LINES_PER_REV      15
#define ENCODER_COUNTS_PER_REV     (ENCODER_LINES_PER_REV * 4)
#define ENCODER_TIMER_PERIOD       0xFFFF
#define ENCODER_TIMER_HALF_PERIOD  0x8000
#define ENCODER_IC_FILTER          10
#define ENCODER_SAMPLE_MS          20

#define gear_num 5
#define KEY_DEBOUNCE_MS            20

typedef enum
{
    gear1 = 0,
    gear2,
    gear3,
    gear4,
    gear5
} GearState;
typedef enum
{
    open = 0,
    close
}Knob_state;//ÐýÅ¥ÊÇ·ñ¿ªÆô
#endif
