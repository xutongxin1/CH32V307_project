//
// Created by xtx on 2023/7/14.
//

#ifndef TJCSCREEN_H_
#define TJCSCREEN_H_

#include "string.h"
#include "stdio.h"
#include "debug.h"
#include "uart.h"

#ifndef TJCSCREEN_UART6_BAUDRATE
#define TJCSCREEN_UART6_BAUDRATE    115200U
#endif

void TJCScreenInit(void);

void TJCSendEnd(void);

void TJCSendValue(char *name, int value);

void TJCSendTxt(char *name, char *value);

void TJCSendAnyProperty(char *object_name, char *property, char *value);

void TJCSendAny(char *any);

void TJCSendTxtWithFloat(char *name, float value);

// void TJCSendTxtFormatted(char *name, const char *format, ...);
#endif //TJCSCREEN_H_
