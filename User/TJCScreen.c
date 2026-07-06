//
// 作者     : xtx
// 创建日期 : 2023/7/14
// 描述     : TJCScreen 串口屏通信协议封装。
//            通过 UART6 发送 HMI 指令（格式：<命令>\xff\xff\xff），
//            用于更新屏幕上的文本、数值等控件属性。
//

#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "TJCScreen.h"

/*********************************************************************
 * @fn      TJCScreenInit
 *
 * @brief   串口屏初始化：配置 UART6 波特率，发送 rest 指令复位屏幕。
 *
 * @return  无
 */
void TJCScreenInit(void) {
    TJCScreenUART6Init(TJCSCREEN_UART6_BAUDRATE);
    TJCSendEnd();
    TJCSendAny("rest");
    Delay_Ms(1000);
    TJCSendEnd();
}

/*********************************************************************
 * @fn      TJCSendEnd
 *
 * @brief   发送指令结束符（三个 0xFF 字节）。
 *          每条 HMI 指令必须以 \xff\xff\xff 结尾。
 *
 * @return  无
 */
void TJCSendEnd(void) {
    TJCScreenUART6SendBuffer((uint8_t *) "\xff\xff\xff", 3);
}

/*********************************************************************
 * @fn      TJCSendValue
 *
 * @brief   设置控件的数值属性。
 *          格式：name.val=value
 *
 * @param   name  - 控件名称
 * @param   value - 要设置的数值
 * @return  无
 */
void TJCSendValue(char *name, int value) {
    char tmp[256]={0};
    sprintf(tmp, "%s.val=%d", name, value);
    TJCScreenUART6SendBuffer((uint8_t *) tmp, strlen(tmp));
    TJCSendEnd();
}

/*********************************************************************
 * @fn      TJCSendTxt
 *
 * @brief   设置控件的文本属性。
 *          格式：name.txt="value"
 *
 * @param   name  - 控件名称
 * @param   value - 要设置的文本
 * @return  无
 */
void TJCSendTxt(char *name, char *value) {
    char tmp[256]={0};
    sprintf(tmp, "%s.txt=\"%s\"", name, value);
    TJCScreenUART6SendBuffer((uint8_t *) tmp, strlen(tmp));
    TJCSendEnd();
}

/*********************************************************************
 * @fn      TJCSendAnyProperty
 *
 * @brief   设置控件的任意属性（通用接口）。
 *          格式：name.property=value
 *
 * @param   object_name - 控件名称
 * @param   property    - 属性名
 * @param   value       - 属性值
 * @return  无
 */
void TJCSendAnyProperty(char *object_name, char *property, char *value) {
    char tmp[256]={0};
    sprintf(tmp, "%s.%s=%s", object_name, property, value);
    TJCScreenUART6SendBuffer((uint8_t *) tmp, strlen(tmp));
    TJCSendEnd();
}

/*********************************************************************
 * @fn      TJCSendAny
 *
 * @brief   发送原始 HMI 指令（不做格式化处理，调用者自行构造指令内容）。
 *
 * @param   any - 完整的 HMI 指令字符串
 * @return  无
 */
void TJCSendAny(char *any) {
    TJCScreenUART6SendBuffer((uint8_t *) any, strlen(any));
    TJCSendEnd();
}

/*********************************************************************
 * @fn      TJCSendTxtWithFloat
 *
 * @brief   设置控件的文本为浮点数（保留两位小数）。
 *          格式：name.txt="x.xx"
 *
 * @param   name  - 控件名称
 * @param   value - 浮点数值
 * @return  无
 */
void TJCSendTxtWithFloat(char *name, const float value) {
    char tmp[256]={0};
    sprintf(tmp, "%s.txt=\"%.02f\"", name, value);
    TJCScreenUART6SendBuffer((uint8_t *) tmp, strlen(tmp));
    TJCSendEnd();
}

/*
 * TJCSendTxtFormatted —— 暂未使用（预留格式化发送接口）
 *
void TJCSendTxtFormatted(char *name, const char *format, ...) {
    char tmp[256] = {0};
    char value_str[200] = {0};
    va_list args;

    va_start(args, format);
    vsprintf(value_str, format, args);
    va_end(args);

    sprintf(tmp, "%s.txt=\"%s\"", name, value_str);

    TJCScreenUART6SendBuffer((const uint8_t *) tmp, strlen(tmp));
    TJCSendEnd();
}
*/
