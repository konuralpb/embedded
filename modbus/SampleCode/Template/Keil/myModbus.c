#include "myModBus.h"
#include "modbusSoft.h"

#include <stdio.h>



void modbus_hw_init(void){
		
	
		RS485_EN=0;

}

void modbus_read(uint8_t input){
			
			modbus_read_to_rx_buffer(input);


}

void modbus_timer_check(){
			modbus_soft_timer_check();

}
void char_send(unsigned char c)
{
	UART_Write(UART0, &c, 1);
	while (!(UART0->FIFOSTS & UART_FIFOSTS_TXEMPTY_Msk));   /* Check Tx Full */
}


void modbus_send(uint8_t* buffer, uint16_t length){
		volatile uint16_t test_uzunluk = length; 
    
    RS485_EN=1; 

    for(uint16_t i = 0; i < test_uzunluk; i++){
        char_send(buffer[i]);
			}
		while(UART_IS_TX_EMPTY(UART0) == 0);
			RS485_EN=0;

		}

