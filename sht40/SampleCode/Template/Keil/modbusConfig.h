#define MODBUS_BAUD_RATE 9600
#define MODBUS_SOFTWARE_VER 1

#define MODBUS_BUFFER_SIZE      256     
#define MODBUS_TIMEOUT_MS       5       
#define RS485_EN               PF4

/* SHT40 sensor registers */
#define MB_INDEX_SHT40_TEMP        11   /* int16, °C × 100 (örn: 2435 = 24.35) */
#define MB_INDEX_SHT40_HUMIDITY    12   /* uint16, %RH × 100 (örn: 4578 = 45.78) */
#define MB_INDEX_SHT40_STATUS      13   /* 0 = OK, diger = son hata kodu */
#define MB_INDEX_SHT40_SERIAL_HI   14   /* serial number high 16-bit */
#define MB_INDEX_SHT40_SERIAL_LO   15   /* serial number low 16-bit  */