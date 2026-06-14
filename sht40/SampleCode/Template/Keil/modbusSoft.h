#ifndef MODBUS_CORE_H
#define MODBUS_CORE_H

#include <stdint.h>

typedef enum {
	MB_INDEX_MB_ID,
	MB_INDEX_MB_BAUD,
	MB_INDEX_SW_VER,
	
	MB_INDEX_TEST = 100,
	MB_INDEX_MAX
} modbus_index_t;

#define REG_COUNT 				MB_INDEX_MAX
#define MODBUS_DEVICE_ID 	150

typedef enum {
    MB_FUNC_READ_COILS               = 0x01, // Dijital Çikis (Röle) Oku
    MB_FUNC_READ_DISCRETE_INPUTS     = 0x02, // Dijital Giris (Buton/Sensör) Oku
    MB_FUNC_READ_HOLDING_REGISTERS   = 0x03, // 16-Bit Yazilabilir Register Oku
    MB_FUNC_READ_INPUT_REGISTERS     = 0x04, // 16-Bit Salt Okunur Register Oku
    MB_FUNC_WRITE_SINGLE_COIL        = 0x05, // Tekli Röle Çek/Birak
    MB_FUNC_WRITE_SINGLE_REGISTER    = 0x06, // Tekli Register Yaz
    MB_FUNC_WRITE_MULTIPLE_COILS     = 0x0F, // Çoklu Röle Yaz
    MB_FUNC_WRITE_MULTIPLE_REGISTERS = 0x10  // Çoklu Register Yaz
} functionCode_t;

void modbus_soft_init(uint8_t id);
void modbus_parse(uint8_t* rx_buffer, uint16_t length);

void modbus_flag_check();
void modbus_read_to_rx_buffer(uint8_t);
void modbus_soft_timer_check();
uint8_t modbus_get_holding_register(uint16_t address, uint16_t* buffer);
uint8_t modbus_set_holding_register(uint16_t address, uint16_t value);
void modbus_update_led_reg(uint8_t channel, uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);
void modbus_led_flag_check();
void modbus_rgb_init();
#endif