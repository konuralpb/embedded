#ifndef DEVICE_CMD_H   
#define DEVICE_CMD_H

#include "NuMicro.h"
#include "rgbController.h"



#define RXBUFSIZE 256


void tmr0_INT();
void uart2_INT();
void relay_init();
void delay_ms(uint32_t ms);
void led_blink(void);
void led_toggle(void);
void serial_command(void);
uint8_t get_time();
uint8_t hex_convert(char a, char b, char c);
void check_command(void);
void relay_check();
void relay_feedback_task();
void main_loop();
#endif 