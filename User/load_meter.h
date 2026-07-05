#ifndef __LOAD_METER_H
#define __LOAD_METER_H

#include "debug.h"

#ifndef LOAD_METER_UART_BAUDRATE
#define LOAD_METER_UART_BAUDRATE      115200U
#endif

#ifndef LOAD_METER_FRAME_MAX_LEN
#define LOAD_METER_FRAME_MAX_LEN      160U
#endif

#ifndef LOAD_METER_CHIP_ID_MAX_LEN
#define LOAD_METER_CHIP_ID_MAX_LEN    16U
#endif

#ifndef LOAD_METER_INFO_MAX_LEN
#define LOAD_METER_INFO_MAX_LEN       32U
#endif

typedef struct
{
    char chip_id[LOAD_METER_CHIP_ID_MAX_LEN];
    char info[LOAD_METER_INFO_MAX_LEN];
    uint32_t current_ma;
    uint32_t voltage_mv;
    uint32_t power_mw;
    uint8_t valid;
} LoadMeterData;

void LoadMeter_Init(void);
uint8_t LoadMeter_Poll(LoadMeterData *data);
uint8_t LoadMeter_GetLatest(LoadMeterData *data);

#endif
