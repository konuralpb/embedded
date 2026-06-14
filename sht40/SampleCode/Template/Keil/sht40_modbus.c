#include "sht40.h"
#include "sht40_modbus.h"
#include "modbusSoft.h"
#include "modbusConfig.h"

int8_t sht40_modbus_update(sht40_handle_t *dev)
{
    int8_t err = sht40_measure(dev, SHT40_CMD_MEASURE_HIGH_PREC);

    if (err == 0) {
        /* Veri artik handle'in içinde — direkt oradan oku */
        int16_t  t_x100  = (int16_t)(dev->temperature * 100.0f);
        uint16_t rh_x100 = (uint16_t)(dev->humidity   * 100.0f);

        modbus_set_holding_register(MB_INDEX_SHT40_TEMP,     (uint16_t)t_x100);
        modbus_set_holding_register(MB_INDEX_SHT40_HUMIDITY, rh_x100);
        modbus_set_holding_register(MB_INDEX_SHT40_STATUS,   0);
    } else {
        modbus_set_holding_register(MB_INDEX_SHT40_STATUS, (uint16_t)(-err));
    }

    return err;
}

void sht40_modbus_publish_serial(sht40_handle_t *dev)
{
    uint32_t serial = 0;
    if (sht40_serial_number(dev, &serial) == 0) {
        modbus_set_holding_register(MB_INDEX_SHT40_SERIAL_HI,
                                     (uint16_t)(serial >> 16));
        modbus_set_holding_register(MB_INDEX_SHT40_SERIAL_LO,
                                     (uint16_t)(serial & 0xFFFF));
    }
}