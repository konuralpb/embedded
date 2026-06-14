#include "NuMicro.h"
#define DATA_FLASH_BASE        0xF000

void flash_init();
static int set_flash_base(uint32_t FDBA);

void flash_single_write(uint32_t adress, uint32_t data);