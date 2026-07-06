//
// 作者     : xtx
// 创建日期 : 2023/7/14
// 描述     : TJCScreen 串口屏通信头文件。
//

#ifndef TJCSCREEN_H_
#define TJCSCREEN_H_

#include "string.h"
#include "stdio.h"
#include "debug.h"
#include "uart.h"

/* 串口屏 UART6 默认波特率 */
#ifndef TJCSCREEN_UART6_BAUDRATE
#define TJCSCREEN_UART6_BAUDRATE    115200U
#endif

/* ---------- 初始化 ---------- */
void TJCScreenInit(void);

/* ---------- 发送指令结束符 ---------- */
void TJCSendEnd(void);

/* ---------- 控件属性设置 ---------- */
void TJCSendValue(char *name, int value);                            /* 设置数值属性  */
void TJCSendTxt(char *name, char *value);                            /* 设置文本属性  */
void TJCSendAnyProperty(char *object_name, char *property, char *value); /* 通用属性接口 */
void TJCSendAny(char *any);                                          /* 发送原始指令  */
void TJCSendTxtWithFloat(char *name, float value);                   /* 设置浮点文本  */

// void TJCSendTxtFormatted(char *name, const char *format, ...);     /* 预留：格式化文本 */
#endif //TJCSCREEN_H_
