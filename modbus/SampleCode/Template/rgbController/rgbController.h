
#include "../rgb.h"
typedef enum {
		RGB_CH_1,
		RGB_CH_2,
		RGB_CH_3,
		RGB_CH_4,
		RGB_CH_5,
		RGB_CH_6,
		RGB_CH_7,
		RGB_CH_8,
		RGB_CH_MAX

} rgb_channel_t;

void rgb_cont_init();
void rgb_cont_update();
void rgb_cont_set(rgb_channel_t,rgbLed_t* , uint8_t);
void rgb_cont_modbus_set(uint16_t channel, uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);