#ifndef SHT40_H
#define SHT40_H

#include <stdint.h>
#include <stddef.h>

/* Default I2C address */
#define SHT40_I2C_ADDR    0x44 


/* SHT40 commands */
typedef enum {
    SHT40_CMD_MEASURE_HIGH_PREC   = 0xFD,
    SHT40_CMD_MEASURE_MED_PREC    = 0xF6,
    SHT40_CMD_MEASURE_LOW_PREC    = 0xE0,
    SHT40_CMD_SERIAL_NUMBER       = 0x89,
    SHT40_CMD_SOFT_RESET          = 0x94,
    SHT40_CMD_HEATER_200mW_1s     = 0x39,
	  SHT40_CMD_HEATER_200mW_100ms  = 0x32,
    SHT40_CMD_HEATER_110mW_1s     = 0x2F,
    SHT40_CMD_HEATER_110mW_100ms  = 0x24,
    SHT40_CMD_HEATER_20mW_1s      = 0x1E,
    SHT40_CMD_HEATER_20mW_100ms   = 0x15,
} sht40_cmd_t;

/* User-provided HAL bindings*/
typedef struct {
		uint8_t i2c_addr;
    int8_t (*i2c_write)(uint8_t addr, const uint8_t *buf, size_t len);
    int8_t (*i2c_read)(uint8_t addr, uint8_t *buf, size_t len);
		void (*i2c_init)(void);
		void (*i2c_deinit)(void);
    void (*delay_ms)(uint32_t ms);
    float temperature; /* Celsius */
    float humidity; /* %RH clamped to [0, 100] */
} sht40_handle_t;

/* API 
 *   Return codes:
 *     0  success
 *    -1  i2c communication failed
 *    -2  crc mismatch
 *    -3  invalid parameter
 */ 

typedef enum{
	SHT40_SUCCESS = 0,
	SHT40_I2C_FAILED = -1,
	SHT40_CRC_MISMATCH = -2,
	SHT40_INVALID_PARAM = -3,
} sht40_error_t;

int8_t sht40_init(sht40_handle_t *dev);
int8_t sht40_deinit(sht40_handle_t *dev);
int8_t sht40_reset(sht40_handle_t *dev);
int8_t sht40_measure(sht40_handle_t *dev, sht40_cmd_t cmd);
int8_t sht40_serial_number(sht40_handle_t *dev, uint32_t *serial);
int8_t sht40_heater(sht40_handle_t *dev, sht40_cmd_t cmd);

#endif /* SHT40_H */