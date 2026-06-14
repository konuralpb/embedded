#ifndef CUSTOM_MODBUS_H
#define CUSTOM_MODBUS_H

#include <stdint.h>
#include "NuMicro.h" 
    
#define MODBUS_BUFFER_SIZE      256     
#define MODBUS_TIMEOUT_MS       5       
#define RS485_EN               PA3

void modbus_read(uint8_t);

void modbus_hw_init();

void modbus_timer_check();

void modbus_flag_check();

void modbus_send(uint8_t* , uint16_t );
#endif