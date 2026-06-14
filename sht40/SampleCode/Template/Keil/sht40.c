#include "sht40.h"

/**
 * @brief  compute crc-8 
 * @param  data pointer to input bytes
 * @param  len  number of bytes to process
 * @return computed 8-bit crc
 *
 * @note   CRC-8 parameters (SHT40 datasheet):
 *           polynomial : 0x31  (x^8 + x^5 + x^4 + 1)
 *           init       : 0xFF
 *           reflect in : no
 *           reflect out: no
 *           final xor  : 0x00
 *         applied to each 2-byte word returned by the sensor;
 *         the third byte of every word is the expected crc.
 */
static uint8_t sht40_crc8(const uint8_t *data, size_t len) {
    uint8_t crc = 0xFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (crc << 1) ^ 0x31 : (crc << 1);
    }
    return crc;
}

/**
 * @brief  private: send a 1-byte command, wait, read two CRC-protected words
 * @param  dev      handle
 * @param  cmd      raw command byte (0xFD, 0x89, 0x39, etc.)
 * @param  delay_ms time to wait after the command before reading
 * @param  word_a   first 16-bit word (e.g. temperature raw)
 * @param  word_b   second 16-bit word (e.g. humidity raw, or low 16 of serial)
 * @return status code
 *         -  0 success
 *         - -1 i2c error
 *				 - -2 crc error
 */
static int8_t sht40_cmd_two_words(sht40_handle_t *dev, uint8_t cmd, uint32_t delay_ms, uint16_t *word_a, uint16_t *word_b)
{
    uint8_t buf[6];

    if (dev->i2c_write(dev->i2c_addr, &cmd, 1) != 0) {
        return SHT40_I2C_FAILED;
    }

    dev->delay_ms(delay_ms);

    if (dev->i2c_read(dev->i2c_addr, buf, 6) != 0) {
        return SHT40_I2C_FAILED;
    }

    if (sht40_crc8(buf,     2) != buf[2]) return SHT40_CRC_MISMATCH;
    if (sht40_crc8(buf + 3, 2) != buf[5]) return SHT40_CRC_MISMATCH;

    *word_a = (uint16_t)((uint16_t)buf[0] << 8 | buf[1]);
    *word_b = (uint16_t)((uint16_t)buf[3] << 8 | buf[4]);

		
    return SHT40_SUCCESS;
}

/**
 * @brief  private: convert raw t and rh words to physical units with clamping
 */
static void sht40_raw_to_data(uint16_t t_raw, uint16_t rh_raw, sht40_handle_t *dev)
{
    dev->temperature = -45.0f + 175.0f * ((float)t_raw  / 65535.0f);
    dev->humidity    =  -6.0f + 125.0f * ((float)rh_raw / 65535.0f);

    if (dev->humidity <   0.0f) dev->humidity =   0.0f;
    if (dev->humidity > 100.0f) dev->humidity = 100.0f;
}

/**
 * @brief     init i2c, reset and try to read the serial number of sensor
 * @param[in] *dev pointer to an sht40 handle structure
 * @return    status code
 *            -  0 success
 *            - -1 i2c communication failed
 *						- -2 crc error
 *            - -3 wrong param
 */
int8_t sht40_init(sht40_handle_t *dev){
		if (!dev) return SHT40_INVALID_PARAM;
		if (!dev->i2c_write || !dev->i2c_read || !dev->delay_ms) return SHT40_INVALID_PARAM;
		
	  if (dev->i2c_init) {
        dev->i2c_init();
    }
			
		dev->delay_ms(1);
	
		int8_t err = sht40_reset(dev);
		if (err != 0) return err;
		uint32_t serial;
		return (sht40_serial_number(dev, &serial));
}

/**
 * @brief     reset and deinit i2c
 * @param[in] *dev pointer to an sht40 handle structure
 * @return    status code
 *            -  0 success
 *            - -1 i2c communication failed
 *						- -2 crc error
 *            - -3 wrong param
 */
int8_t sht40_deinit(sht40_handle_t *dev)
{
    if (!dev) return SHT40_INVALID_PARAM;

    if (dev->i2c_write && dev->delay_ms) {
        sht40_reset(dev);   
    }

    if (dev->i2c_deinit) {
        dev->i2c_deinit();
    }

    return SHT40_SUCCESS;
}

/**
 * @brief     soft reset the sensor
 * @param[in] *dev pointer to an sht40 handle structure
 * @return    status code
 *            -  0 success
 *            - -1 i2c communication failed
 *            - -3 wrong param
 */
int8_t sht40_reset(sht40_handle_t *dev)
{
    if (!dev) return SHT40_INVALID_PARAM;

    uint8_t cmd = (uint8_t)SHT40_CMD_SOFT_RESET;

    if (dev->i2c_write(dev->i2c_addr, &cmd, 1) != 0) {
        return SHT40_I2C_FAILED;
    }

    dev->delay_ms(2);   /* max 1 ms per datasheet, 2 for margin */

    return SHT40_SUCCESS;
}

/**
 * @brief     measure temp and humidity
 * @param[in] *dev pointer to a sht40 handle structure
 * @param[in] cmd command(high,med,low prec)
 * @param[out] *dev pointer to a sht40 handle structure
 * @return    status code
 *            -  0 success
 *            - -1 i2c error
 *						- -2 crc error
 *						- -3 wrong param
 */
int8_t sht40_measure(sht40_handle_t *dev, sht40_cmd_t cmd) {
    if (!dev) return SHT40_INVALID_PARAM;
	
    uint32_t delay_ms;
    switch (cmd) {
        case SHT40_CMD_MEASURE_HIGH_PREC: delay_ms = 10; break;
        case SHT40_CMD_MEASURE_MED_PREC:  delay_ms = 5;  break;
        case SHT40_CMD_MEASURE_LOW_PREC:  delay_ms = 2;  break;
        default: return SHT40_INVALID_PARAM;
    }
		
    uint16_t t_raw, rh_raw;
    int8_t err = sht40_cmd_two_words(dev, (uint8_t)cmd, delay_ms, &t_raw, &rh_raw);
    if (err != 0) return err;

    sht40_raw_to_data(t_raw, rh_raw, dev);
    return SHT40_SUCCESS;
}


/**
 * @brief      read the sensor's 32-bit unique serial number
 * @param[in]  *dev    pointer to an sht40 handle structure
 * @param[out] *serial pointer to 32-bit serial output
 * @return     status code
 *             - 0  success
 *             - -1 i2c communication failed
 *             - -2 crc mismatch 
 *             - -3 wrong param
 */
int8_t sht40_serial_number(sht40_handle_t *dev, uint32_t *serial)
{
    if (!dev || !serial) return SHT40_INVALID_PARAM;

    uint16_t hi, lo;
    int8_t err = sht40_cmd_two_words(dev, (uint8_t)SHT40_CMD_SERIAL_NUMBER, 1, &hi, &lo);
    if (err != 0) return err;

    *serial = ((uint32_t)hi << 16) | (uint32_t)lo;
    return SHT40_SUCCESS;
}

/**
 * @brief      activate the on-die heater and read t+rh during heating
 * @param[in]  *dev pointer to an sht40 handle structure
 * @param[in]  cmd  heater command (power level + duration)
 * @param[out] *dev pointer to a sht40 handle structure
 * @return     status code
 *             - 0  success
 *             - -1 i2c communication failed
 *             - -2 crc mismatch in response
 *             - -3 wrong param
 * @note       max duty cycle 10 % per datasheet, do not exceed.
 *             ambient must be below 65 c. heater is for condensation
 *             recovery / creep correction, not continuous use.
 *             temperature reading will be elevated by self-heating —
 *             do not use it as the ambient temperature.
 */
int8_t sht40_heater(sht40_handle_t *dev, sht40_cmd_t cmd)
{
    if (!dev) return SHT40_INVALID_PARAM;

    uint32_t delay_ms;
    switch (cmd) {
        case SHT40_CMD_HEATER_200mW_1s:
        case SHT40_CMD_HEATER_110mW_1s:
        case SHT40_CMD_HEATER_20mW_1s:
            delay_ms = 1100;
            break;
        case SHT40_CMD_HEATER_200mW_100ms:
        case SHT40_CMD_HEATER_110mW_100ms:
        case SHT40_CMD_HEATER_20mW_100ms:
            delay_ms = 110;
            break;
        default:
            return SHT40_INVALID_PARAM;
    }

    uint16_t t_raw, rh_raw;
    int8_t err = sht40_cmd_two_words(dev, (uint8_t)cmd, delay_ms, &t_raw, &rh_raw);
    if (err != 0) return err;

    sht40_raw_to_data(t_raw, rh_raw, dev);
    return SHT40_SUCCESS;
}

