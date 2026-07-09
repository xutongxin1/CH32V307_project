/********************************** (C) COPYRIGHT *******************************
* 文件名     : load_meter.c
* 描述       : 电子负载仪通信协议解析。
*             通过 UART2 接收 <chip_id,203>{"I":"xxx","V":"xxx","info":"xxx"} 格式
*             的 JSON 状态上报，解析电流、电压、功率等信息供上位机展示。
*             通信接口：UART2, 115200, 8N1。
*******************************************************************************/
#include "load_meter.h"
#include "uart.h"
#include <string.h>

/* 电子负载仪状态上报命令码 */
#define LOAD_METER_REPORT_STATUS_CMD    "203"

/* ========================== 帧解析器结构体 ========================== */

/* 帧接收状态机 */
typedef struct
{
    char frame[LOAD_METER_FRAME_MAX_LEN];   /* 帧缓冲区                          */
    uint16_t len;                           /* 当前帧长度                        */
    uint8_t receiving;                      /* 是否正在接收帧                    */
    uint8_t header_done;                    /* 帧头是否完整（收到 '>' 后置位）   */
    int16_t brace_depth;                    /* JSON 花括号嵌套深度（'>'之后开始计数）*/
} LoadMeterParser;

/* ========================== 模块级全局变量 ========================== */
static LoadMeterParser s_load_meter_parser = {{0}, 0, 0, 0};
static LoadMeterData   s_load_meter_latest = {{0}, {0}, 0, 0, 0, 0};

/* ========================== 帧解析器内部操作 ========================== */

/*********************************************************************
 * @fn      LoadMeter_ResetParser
 *
 * @brief   重置帧解析器状态机。
 *
 * @return  无
 */
static void LoadMeter_ResetParser(void)
{
    s_load_meter_parser.len = 0;
    s_load_meter_parser.receiving = 0;
    s_load_meter_parser.header_done = 0;
    s_load_meter_parser.brace_depth = 0;
}

/*********************************************************************
 * @fn      LoadMeter_StartFrame
 *
 * @brief   开始接收新帧（检测到 '<' 起始符时调用）。
 *           将 '<' 写入帧缓冲区并置位接收标志。
 *
 * @return  无
 */
static void LoadMeter_StartFrame(void)
{
    s_load_meter_parser.len = 0;
    s_load_meter_parser.receiving = 1;
    s_load_meter_parser.header_done = 0;
    s_load_meter_parser.brace_depth = 0;
    s_load_meter_parser.frame[s_load_meter_parser.len++] = '<';
    s_load_meter_parser.frame[s_load_meter_parser.len] = '\0';
}

/*********************************************************************
 * @fn      LoadMeter_AppendByte
 *
 * @brief   向帧缓冲区追加一个字节。
 *           缓冲区满时自动重置解析器。
 *
 * @param   byte - 要追加的字节
 * @return  1 = 成功, 0 = 缓冲区满
 */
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

/* ========================== JSON 解析辅助函数 ========================== */

/*********************************************************************
 * @fn      LoadMeter_CopyLimit
 *
 * @brief   安全字符串拷贝（带长度限制，确保以 '\0' 结尾）。
 *
 * @param   dest     - 目标缓冲区
 * @param   dest_len - 目标缓冲区长度
 * @param   src      - 源字符串
 * @param   src_len  - 要拷贝的长度
 * @return  无
 */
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

/*********************************************************************
 * @fn      LoadMeter_FindJsonStringValue
 *
 * @brief   在 JSON 字符串中查找指定 key 的字符串值起始位置。
 *           简易 JSON 解析器，仅支持 {"key":"value"} 格式的顶层字段。
 *
 * @param   json - JSON 字符串
 * @param   key  - 要查找的键名
 * @return  值字符串起始指针（指向 '"' 之后），未找到返回 NULL
 */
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

        /* 比较 key 名称 */
        if(((uint16_t)(key_end - key_start) == key_len) &&
           (strncmp(key_start, key, key_len) == 0))
        {
            /* 跳过冒号及空白字符 */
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

/*********************************************************************
 * @fn      LoadMeter_ParseJsonStringUint
 *
 * @brief   从 JSON 字符串中解析 "key":"<数字>" 格式的无符号整数值。
 *           带溢出保护（超过 2^32-1 返回失败）。
 *
 * @param   json  - JSON 字符串
 * @param   key   - 键名
 * @param   value - [出参] 解析结果
 * @return  1 = 成功, 0 = 失败
 */
static uint8_t LoadMeter_ParseJsonStringUint(const char *json, const char *key, uint32_t *value)
{
    const char *value_start = LoadMeter_FindJsonStringValue(json, key);
    uint32_t result = 0;
    uint8_t digit_count = 0;

    if(value_start == 0)
    {
        return 0;
    }

    /* 逐位解析数字，带溢出保护 */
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

/*********************************************************************
 * @fn      LoadMeter_ParseJsonString
 *
 * @brief   从 JSON 字符串中解析 "key":"<字符串>" 格式的字符串值。
 *
 * @param   json     - JSON 字符串
 * @param   key      - 键名
 * @param   dest     - 目标缓冲区
 * @param   dest_len - 目标缓冲区长度
 * @return  无（解析失败时 dest 为空字符串）
 */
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

/* ========================== 帧解析主逻辑 ========================== */

/*********************************************************************
 * @fn      LoadMeter_ParseFrame
 *
 * @brief   解析完整的负载仪上报帧。
 *           格式：<chip_id,203>{JSON}
 *           解析 chip_id、电流、电压、info，并计算功率。
 *
 * @param   frame - 完整的帧字符串
 * @param   data  - [出参] 解析结果
 * @return  1 = 成功, 0 = 格式错误
 */
static uint8_t LoadMeter_ParseFrame(const char *frame, LoadMeterData *data)
{
    const char *comma = strchr(frame, ',');
    const char *header_end = strchr(frame, '>');
    const char *json;
    uint64_t power_mw;

    /* 基本帧结构校验：<...> 包含 ,202 */
    if((frame[0] != '<') || (comma == 0) || (header_end == 0) || (comma > header_end))
    {
        return 0;
    }

    /* 校验命令码为 "202" */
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

    /* 解析 chip_id（',' 之前的部分） */
    LoadMeter_CopyLimit(data->chip_id,
                        LOAD_METER_CHIP_ID_MAX_LEN,
                        frame + 1,
                        (uint16_t)(comma - frame - 1));

    /* 解析电流（mA） */
    if(LoadMeter_ParseJsonStringUint(json, "I", &data->current_ma) == 0)
    {
        return 0;
    }

    /* 解析电压（mV） */
    if(LoadMeter_ParseJsonStringUint(json, "V", &data->voltage_mv) == 0)
    {
        return 0;
    }

    /* 解析附加信息（可选） */
    LoadMeter_ParseJsonString(json, "info", data->info, LOAD_METER_INFO_MAX_LEN);

    /* 计算功率：P(mW) = I(mA) × V(mV) / 1000，带 64 位中间值防溢出 */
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

/*********************************************************************
 * @fn      LoadMeter_ProcessByte
 *
 * @brief   处理单个接收字节。
 *           维护帧接收状态机：检测 '<' 起始，通过花括号深度计数
 *           判断 JSON 结尾（支持嵌套对象和数组），而非简单匹配单个 '}'。
 *
 * @param   byte - 当前接收的字节
 * @param   data - [出参] 若帧解析成功，存放解析结果
 * @return  1 = 解析到一个完整帧, 0 = 未完成或失败
 */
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
        s_load_meter_parser.brace_depth = 0;
        return 0;
    }

    /* 帧头完整后，通过花括号深度计数检测 JSON 结尾 */
    if(s_load_meter_parser.header_done != 0U)
    {
        if(byte == '{')
        {
            s_load_meter_parser.brace_depth++;
        }
        else if(byte == '}')
        {
            s_load_meter_parser.brace_depth--;
            /* 深度归零 → 最外层 JSON 对象闭合，帧完整 */
            if(s_load_meter_parser.brace_depth <= 0)
            {
                s_load_meter_parser.receiving = 0;
                return LoadMeter_ParseFrame(s_load_meter_parser.frame, data);
            }
        }
    }

    return 0;
}

/* ========================== 公开 API ========================== */

/*********************************************************************
 * @fn      LoadMeter_Init
 *
 * @brief   电子负载仪模块初始化：重置解析器并初始化 UART2。
 *
 * @return  无
 */
void LoadMeter_Init(void)
{
    LoadMeter_ResetParser();
    memset(&s_load_meter_latest, 0, sizeof(s_load_meter_latest));
    UART2_Init(LOAD_METER_UART_BAUDRATE);
}

/*********************************************************************
 * @fn      LoadMeter_Poll
 *
 * @brief   轮询 UART2 环形缓冲区，处理所有可读取字节。
 *           每收到一个完整帧就更新内部缓存的最新负载数据。
 *
 * @param   data - [出参] 若有新数据则拷贝到此结构体（可为 NULL 仅更新内部缓存）
 * @return  1 = 本周期有新数据更新, 0 = 无新数据
 */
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

/*********************************************************************
 * @fn      LoadMeter_Feed
 *
 * @brief   喂入原始字节流到帧解析器。
 *           与 LoadMeter_Poll 的区别：不从 UART2 环形缓冲区读取，
 *           而是直接处理调用者提供的字节数组。每解析到一个完整帧
 *           就更新内部缓存。
 *
 * @param   data - 原始字节数组
 * @param   len  - 字节数
 * @return  1 = 本周期有新数据更新, 0 = 无新数据
 */
uint8_t LoadMeter_Feed(const uint8_t *data, uint16_t len)
{
    LoadMeterData parsed;
    uint8_t updated = 0;
    uint16_t i;

    if(data == 0)
    {
        return 0;
    }

    for(i = 0; i < len; i++)
    {
        if(LoadMeter_ProcessByte(data[i], &parsed) != 0U)
        {
            s_load_meter_latest = parsed;
            updated = 1;
        }
    }

    return updated;
}

/*********************************************************************
 * @fn      LoadMeter_GetLatest
 *
 * @brief   获取最新的负载仪数据（不从 UART2 读取新数据）。
 *
 * @param   data - [出参] 数据拷贝目标
 * @return  1 = 有有效数据, 0 = 尚无有效数据
 */
uint8_t LoadMeter_GetLatest(LoadMeterData *data)
{
    if((s_load_meter_latest.valid == 0U) || (data == 0))
    {
        return 0;
    }

    *data = s_load_meter_latest;
    return 1;
}
