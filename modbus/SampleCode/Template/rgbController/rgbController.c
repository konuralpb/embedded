/*

rgbcontinit
rgbcontupdate
rgbcont set (ch, r, g, b, brithness)
*/

#include "../rgb.h"
#include "rgbController.h"

rgbLed_t led_buffer[8];
uint8_t led_bright[8];



void rgb_cont_init(){
		rgbInit();
		
			for (int i =0; i < 8; i++)
		{
			led_buffer[i].r = 255;
			led_buffer[i].b = 0;
			led_buffer[i].g = 0;
			led_bright[i] = 100;
		}
		
		for (int i =0; i < 8; i++)
		{
			rgbSend(&led_buffer[i], 100);
		}
		
	
}

void rgb_cont_update(void){
		
		for (int i = 0; i < RGB_CH_MAX; i++) {
        rgbSend(&led_buffer[i], led_bright[i]);
    }
   
}

void rgb_cont_set(rgb_channel_t channel, rgbLed_t* led, uint8_t brightness){
	
			led_buffer[channel].r = led->r;
			led_buffer[channel].g = led->g;
			led_buffer[channel].b = led->b;
			led_bright[channel] = brightness;
				
}

void rgb_cont_modbus_set(uint16_t led, uint8_t r, uint8_t g, uint8_t b, uint8_t brightness){
			rgb_channel_t channel = (rgb_channel_t)led;
			led_buffer[channel].r = r;
			led_buffer[channel].g = g;
			led_buffer[channel].b = b;
			led_bright[channel] = brightness;

}