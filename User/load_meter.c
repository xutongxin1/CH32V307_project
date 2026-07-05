#include "load_meter.h"
#include "uart.h"
#include <string.h>

#define LOAD_METER_REPORT_STATUS_CMD    "202"

typedef struct
{
    char frame[LOAD_METER_FRAME_MAX_LEN];
    uint16_t len;
    uint8_t receiving;
    uint8_t header_done;
} LoadMeterParser;

static LoadMeterParser s_load_meter_parser = {{0}, 0, 0, 0};
static LoadMeterData s_load_meter_latest = {{0}, {0}, 0, 0, 0, 0};

static void LoadMeter_ResetParser(void)
{
    s_load_meter_parser.len = 0;
    s_load_meter_parser.receiving = 0;
    s_load_meter_parser.header_done = 0;
}

static void LoadMeter_StartFrame(void)
{
    s_load_meter_parser.len = 0;
    s_load_meter_parser.receiving = 1;
    s_load_meter_parser.header_done = 0;
    s_load_meter_parser.frame[s_load_meter_parser.len++] = '<';
    s_load_meter_parser.frame[s_load_meter_parser.len] = '\0';
}

static uint8_t LoadMeter_AppendByte(uint8_t byte)
{
    if(s_load_meter_parser.len >= (LOAD_METER_FRAME_MAX_LEN - 1U))
    {
        LoadMeter_ResetParser();
        return 0;
    }

    s_load_meter_parser.frame[s_load_meter_parser.len++] = (char)byte;
    s_load_meter_parser.frame[s_load_meter_parser.len] = '\0';
    return 1;
}

static void LoadMeter_CopyLimit(char *dest, uint16_t dest_len, const char *src, uint16_t src_len)
{
    uint16_t copy_len = src_len;

    if(dest_len == 0U)
    {
        return;
    }

    if(copy_len >= dest_len)
    {
        copy_len = dest_len - 1U;
    }

    memcpy(dest, src, copy_len);
    dest[copy_len] = '\0';
}

static const char *LoadMeter_FindJsonStringValue(const char *json, const char *key)
{
    const char *pos = json;
    uint16_t key_len = (uint16_t)strlen(key);

    while((pos = strchr(pos, '"')) != 0)
    {
        const char *key_start = pos + 1;
        const char *key_end = strchr(key_start, '"');
        const char *colon;

        if(key_end == 0)
        {
            return 0;
        }

        if(((uint16_t)(key_end - key_start) == key_len) &&
           (strncmp(key_start, key, key_len) == 0))
        {
            colon = key_end + 1;
            while((*colon == ' ') || (*colon == '\t') || (*colon == '\r') || (*colon == '\n'))
            {
                colon++;
            }

            if(*colon == ':')
            {
                colon++;
                while((*colon == ' ') || (*colon == '\t') || (*colon == '\r') || (*colon == '\n'))
                {
                    colon++;
                }

                if(*colon != '"')
                {
                    return 0;
                }

                return colon + 1;
            }
        }

        pos = key_end + 1;
    }

    return 0;
}

static uint8_t LoadMeter_ParseJsonStringUint(const char *json, const char *key, uint32_t *value)
{
    const char *value_start = LoadMeter_FindJsonStringValue(json, key);
    uint32_t result = 0;
    uint8_t digit_count = 0;

    if(value_start == 0)
    {
        return 0;
    }

    while((*value_start >= '0') && (*value_start <= '9'))
    {
        uint8_t digit = (uint8_t)(*value_start - '0');

        if((result > 429496729U) ||
           ((result == 429496729U) && (digit > 5U)))
        {
            return 0;
        }

        result = (result * 10U) + digit;
        value_start++;
        digit_count++;
    }

    if((digit_count == 0U) || (*value_start != '"'))
    {
        return 0;
    }

    *value = result;
    return 1;
}

static void LoadMeter_ParseJsonString(const char *json, const char *key, char *dest, uint16_t dest_len)
{
    const char *value_start = LoadMeter_FindJsonStringValue(json, key);
    const char *value_end;

    if(dest_len == 0U)
    {
        return;
    }

    dest[0] = '\0';

    if(value_start == 0)
    {
        return;
    }

    value_end = strchr(value_start, '"');
    if(value_end == 0)
    {
        return;
    }

    LoadMeter_CopyLimit(dest, dest_len, value_start, (uint16_t)(value_end - value_start));
}

static uint8_t LoadMeter_ParseFrame(const char *frame, LoadMeterData *data)
{
    const char *comma = strchr(frame, ',');
    const char *header_end = strchr(frame, '>');
    const char *json;
    uint64_t power_mw;

    if((frame[0] != '<') || (comma == 0) || (header_end == 0) || (comma > header_end))
    {
        return 0;
    }

    if(((uint16_t)(header_end - comma - 1) != 3U) ||
       (strncmp(comma + 1, LOAD_METER_REPORT_STATUS_CMD, 3U) != 0))
    {
        return 0;
    }

    json = header_end + 1;
    if(*json != '{')
    {
        return 0;
    }

    memset(data, 0, sizeof(*data));
    LoadMeter_CopyLimit(data->chip_id,
                        LOAD_METER_CHIP_ID_MAX_LEN,
                        frame + 1,
                        (uint16_t)(comma - frame - 1));

    if(LoadMeter_ParseJsonStringUint(json, "I", &data->current_ma) == 0)
    {
        return 0;
    }

    if(LoadMeter_ParseJsonStringUint(json, "V", &data->voltage_mv) == 0)
    {
        return 0;
    }

    LoadMeter_ParseJsonString(json, "info", data->info, LOAD_METER_INFO_MAX_LEN);

    power_mw = ((uint64_t)data->current_ma * (uint64_t)data->voltage_mv) / 1000ULL;
    if(power_mw > 0xFFFFFFFFULL)
    {
        data->power_mw = 0xFFFFFFFFU;
    }
    else
    {
        data->power_mw = (uint32_t)power_mw;
    }

    data->valid = 1;
    return 1;
}

static uint8_t LoadMeter_ProcessByte(uint8_t byte, LoadMeterData *data)
{
    if(byte == '<')
    {
        LoadMeter_StartFrame();
        return 0;
    }

    if(s_load_meter_parser.receiving == 0U)
    {
        return 0;
    }

    if(LoadMeter_AppendByte(byte) == 0U)
    {
        return 0;
    }

    if(byte == '>')
    {
        s_load_meter_parser.header_done = 1;
    }

    if((s_load_meter_parser.header_done != 0U) && (byte == '}'))
    {
        s_load_meter_parser.receiving = 0;
        return LoadMeter_ParseFrame(s_load_meter_parser.frame, data);
    }

    return 0;
}

void LoadMeter_Init(void)
{
    LoadMeter_ResetParser();
    memset(&s_load_meter_latest, 0, sizeof(s_load_meter_latest));
    UART2_Init(LOAD_METER_UART_BAUDRATE);
}

uint8_t LoadMeter_Poll(LoadMeterData *data)
{
    LoadMeterData parsed;
    uint8_t updated = 0;

    while(UART2_RxAvailable() > 0U)
    {
        if(LoadMeter_ProcessByte(UART2_ReadByte(), &parsed) != 0U)
        {
            s_load_meter_latest = parsed;
            updated = 1;
        }
    }

    if((updated != 0U) && (data != 0))
    {
        *data = s_load_meter_latest;
    }

    return updated;
}

uint8_t LoadMeter_GetLatest(LoadMeterData *data)
{
    if((s_load_meter_latest.valid == 0U) || (data == 0))
    {
        return 0;
    }

    *data = s_load_meter_latest;
    return 1;
}
