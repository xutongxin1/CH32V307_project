/********************************** (C) COPYRIGHT *******************************
* 文件名     : load_meter.h
* 描述       : 电子负载仪通信协议头文件。
*******************************************************************************/
#ifndef __LOAD_METER_H
#define __LOAD_METER_H

#include "debug.h"

/* ========================== 通信参数 ========================== */
#ifndef LOAD_METER_UART_BAUDRATE
#define LOAD_METER_UART_BAUDRATE      115200U   /* UART2 波特率                      */
#endif

#ifndef LOAD_METER_FRAME_MAX_LEN
#define LOAD_METER_FRAME_MAX_LEN      160U      /* 帧缓冲区最大长度                  */
#endif

#ifndef LOAD_METER_CHIP_ID_MAX_LEN
#define LOAD_METER_CHIP_ID_MAX_LEN    16U       /* chip_id 字符串最大长度            */
#endif

#ifndef LOAD_METER_INFO_MAX_LEN
#define LOAD_METER_INFO_MAX_LEN       32U       /* info 字符串最大长度               */
#endif

/* ========================== 数据结构 ========================== */

/* 负载仪解析后的状态数据 */
typedef struct
{
    char chip_id[LOAD_METER_CHIP_ID_MAX_LEN];   /* 芯片标识                          */
    char info[LOAD_METER_INFO_MAX_LEN];          /* 附加信息                          */
    uint32_t current_ma;                         /* 电流（mA）                        */
    uint32_t voltage_mv;                         /* 电压（mV）                        */
    uint32_t power_mw;                           /* 功率（mW, 由 I×V 计算）           */
    uint8_t valid;                               /* 数据有效标志                      */
} LoadMeterData;

/* ========================== 公开 API ========================== */

void    LoadMeter_Init(void);                    /* 初始化模块（含 UART2 初始化）     */
uint8_t LoadMeter_Poll(LoadMeterData *data);     /* 轮询处理，有完整帧时更新 data     */
uint8_t LoadMeter_Feed(const uint8_t *data, uint16_t len); /* 喂入原始字节，有完整帧时更新内部缓存 */
uint8_t LoadMeter_GetLatest(LoadMeterData *data);/* 获取最新缓存数据（不读取 UART）   */

#endif
