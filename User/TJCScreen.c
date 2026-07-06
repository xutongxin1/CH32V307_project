//
// Created by xtx on 2023/7/14.
//

#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "TJCScreen.h"

void TJCScreenInit(void) {
    TJCScreenUART6Init(TJCSCREEN_UART6_BAUDRATE);
    TJCSendEnd();
    TJCSendAny("rest");
    Delay_Ms(1000);
    TJCSendEnd();
}

void TJCSendEnd(void) {
    TJCScreenUART6SendBuffer((uint8_t *) "\xff\xff\xff", 3);
}

void TJCSendValue(char *name, int value) {
    char tmp[256]={0};
    sprintf(tmp, "%s.val=%d", name, value);
    TJCScreenUART6SendBuffer((uint8_t *) tmp, strlen(tmp));
    TJCSendEnd();
}

void TJCSendTxt(char *name, char *value) {
    char tmp[256]={0};
    sprintf(tmp, "%s.txt=\"%s\"", name, value);
    TJCScreenUART6SendBuffer((uint8_t *) tmp, strlen(tmp));
    TJCSendEnd();
}

void TJCSendAnyProperty(char *object_name, char *property, char *value) {
    char tmp[256]={0};
    sprintf(tmp, "%s.%s=%s", object_name, property, value);
    TJCScreenUART6SendBuffer((uint8_t *) tmp, strlen(tmp));
    TJCSendEnd();
}

void TJCSendAny(char *any) {
    TJCScreenUART6SendBuffer((uint8_t *) any, strlen(any));
    TJCSendEnd();
}
void TJCSendTxtWithFloat(char *name, const float value) {
    char tmp[256]={0};
    sprintf(tmp, "%s.txt=\"%.02f\"", name, value);
    TJCScreenUART6SendBuffer((uint8_t *) tmp, strlen(tmp));
    TJCSendEnd();
}
// void TJCSendTxtFormatted(char *name, const char *format, ...) {
//     char tmp[256] = {0};
//     char value_str[200] = {0};
//     va_list args;
//
//     // Format variable arguments
//     va_start(args, format);
//     vsprintf(value_str, format, args);
//     va_end(args);
//
//     // Build final command string
//     sprintf(tmp, "%s.txt=\"%s\"", name, value_str);
//
//     // Send command
//     TJCScreenUART6SendBuffer((const uint8_t *) tmp, strlen(tmp));
//     TJCSendEnd();
// }
