#include "myLib.h"
#include <stdio.h>
#include "NuMicro.h"
#include "config.h"
#include "myModBus.h"
#include "relayController.h"
#include "modbusSoft.h"
#include "flash.h"

volatile uint32_t tmr_int_cnt = 0;
volatile uint32_t serial_flag =0;
volatile uint8_t check_flag=0;


uint8_t recData[RXBUFSIZE]  = {0};
volatile uint32_t Rbytes = 0;
volatile uint32_t Rhead  = 0;
volatile uint32_t Rtail  = 0;
volatile uint8_t flag_start=0;
volatile uint8_t str_index = 0;
volatile uint8_t end_index = 0;
	uint8_t tempLength = 1;
uint8_t tempBuffer[1] = {4};


uint8_t get_time(){
	return tmr_int_cnt;

}
void delay_ms(uint32_t ms){
		uint32_t start_time=tmr_int_cnt;
		while((tmr_int_cnt-start_time)<ms){
				__asm("NOP");
		}
}

void led_blink(){
	
	PC6 ^= 1;
		PC7 = !PC6;
			

}

void led_toggle(){
		PC6 ^= 1;
		PC7 ^=1;

}

void serial_command(){
			uint32_t	i=5;
			while(recData[i] != '\n'){
					printf("%c", recData[i]);
					i++;
				}
			printf("\n");
			
			
}


void tmr0_INT(){	
		tmr_int_cnt++;
					modbus_timer_check();
					if(tmr_int_cnt % 10 == 0){
					
							check_flag = 1;
							
							//modbus_send(&tempBuffer, tempLength);
					
					}
					if(tmr_int_cnt % 400 ==0){
							led_blink();
					}
					if(tmr_int_cnt % 1800 ==0){
      

						uint32_t gercek_flash_degeri = FMC_Read(DATA_FLASH_BASE); 

						printf("Gercek Flash Degeri: %d\n", gercek_flash_degeri);
					}

}

void uart2_INT(){
	uint8_t u8InChar = 0xFF;
	u8InChar = UART_READ(UART2);
		if(Rtail < RXBUFSIZE -1 ){
					recData[Rtail] = u8InChar;
					Rtail++;
		}
			if(u8InChar=='\n'){
					serial_flag=1;
					
			}
				
}

uint8_t hex_convert(char a, char b, char c){
			uint8_t result =0;
		result += (a - '0') * 100 + (b -'0') * 10 + (c-'0');
			return result;
}
void check_command(){
		relay_channel_t role_enum;
		rgb_channel_t rgb_enum;

		if(( Rtail >= 5) && (recData[0] == '#') && (recData[1] == 'S') && (recData[2] == 'E') && (recData[3] == 'R') && (recData[4] == '#')){
			serial_command();
	}
		else if(( Rtail >= 10) && (recData[0] == 'R') && (recData[1] == 'E') && (recData[2] == 'L') && (recData[3] == '_') && (recData[4] == 'S')  && (recData[5] == 'E') && (recData[6] == 'T'))
		{
			role_enum = (relay_channel_t)(recData[8] - '0' - 1);
			relay_set(role_enum, recData[10]);
		}
		else if(( Rtail >= 7) && (recData[0] == 'R') && (recData[1] == 'E') && (recData[2] == 'L') && (recData[3] == '_') && (recData[4] == 'F')  && (recData[5] == 'B'))
		{
			role_enum = (relay_channel_t)(recData[7] - '0' - 1);
			relay_feedback(role_enum);
		}//RGB_SET_1_RRR_GGG_BBB_100
		else if(( Rtail >=24) && (recData[0] == 'R') && (recData[1] == 'G') && (recData[2] == 'B') && (recData[3] == '_') && (recData[4] == 'S')  && (recData[5] == 'E') && (recData[6] == 'T')){
			
			uint16_t r = hex_convert(recData[10], recData[11], recData[12]);
			uint16_t g = hex_convert(recData[14],recData[15],recData[16]);
			uint16_t b = hex_convert(recData[18],recData[19],recData[20]);
			uint16_t brightness = hex_convert(recData[22],recData[23],recData[24]);
			rgbLed_t rgbObj = {r, b, g};
			rgb_enum =(rgb_channel_t)(recData[8] - '0' -1);
			
			rgb_cont_set(rgb_enum, &rgbObj, brightness);
			modbus_update_led_reg(recData[8] - '0' -1, r,g,b, brightness);
			rgb_cont_update();
		}
		
		Rtail=0;
		
}
//rgb registeri olsun ona sifre girilince ayarlar setlensin, parlaklik ayari, her kanal için rgb ayri ayri




void main_loop(){
		if(check_flag == 1){
				relay_check();
				check_flag =0;
		
		
		}
		
		relay_feedback_task();
		if(serial_flag == 1){
				check_command();
				serial_flag = 0;
		
		}
		
		modbus_flag_check();
		
		
}