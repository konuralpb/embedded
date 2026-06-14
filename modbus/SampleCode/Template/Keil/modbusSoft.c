
#include "myModBus.h"
#include "modbusSoft.h"
#include "modbusConfig.h"
#include "rgbController.h"
#include "flash.h"

static void Petit_CRC16(const unsigned char Data, unsigned int* modbusCRC);

volatile uint16_t modbus_holding_regs[REG_COUNT] = {0};
uint8_t modbus_tx_buffer[MODBUS_BUFFER_SIZE];
volatile uint16_t modbus_tx_index = 0;
unsigned int modbusCRC   = 0xFFFF;
volatile uint8_t  modbus_packet_ready = 0; 
uint8_t  modbus_rx_buffer[MODBUS_BUFFER_SIZE];
volatile uint16_t modbus_rx_index = 0;
volatile uint16_t modbus_timer = 0;
volatile uint16_t led_reg_str = 40;

void modbus_soft_init(uint8_t id)
{
	
	modbus_holding_regs[MB_INDEX_MB_ID] = (uint16_t)(id);
	modbus_holding_regs[MB_INDEX_MB_BAUD] = MODBUS_BAUD_RATE;
	modbus_holding_regs[MB_INDEX_SW_VER] = MODBUS_SOFTWARE_VER;

	modbus_rx_index = 0;
	modbus_timer = 0;
	modbus_packet_ready = 0;
	modbus_rgb_init();
}

static void Petit_CRC16(const unsigned char Data, unsigned int* modbusCRC)
{
    unsigned int i;

    *modbusCRC = *modbusCRC ^(unsigned int) Data;
    for (i = 8; i > 0; i--)
    {
        if (*modbusCRC & 0x0001)
				{
					*modbusCRC = (*modbusCRC >> 1) ^ 0xA001;
				}
        else
				{
					*modbusCRC >>= 1;
				} 
    }
}
void modbus_send_with_crc(uint8_t* buffer, uint16_t length){
			modbusCRC = 0xFFFF;

				for (uint16_t i = 0; i < length; i++) {
						Petit_CRC16(buffer[i], &modbusCRC);
				}
				

				buffer[length] = modbusCRC & 0xFF;
				buffer[length + 1] = (modbusCRC >> 8) & 0xFF;
				
				modbus_send(buffer, length + 2);



}

void modbus_send_exception(uint8_t function_code, uint8_t exception_code){
			modbus_tx_buffer[0] = MODBUS_DEVICE_ID;
			modbus_tx_buffer[1] = function_code | 0x80; 
    
			modbus_tx_buffer[2] = exception_code;
			
			modbus_send_with_crc(modbus_tx_buffer, 3);

}


uint8_t modbus_get_holding_register(uint16_t address, uint16_t* buffer){
			if(address > REG_COUNT || buffer == NULL){
					return 1;
			}
			*buffer = modbus_holding_regs[address];
			
			return 0;


}

uint8_t modbus_set_holding_register(uint16_t address, uint16_t value){
				
			if(address > REG_COUNT ){
					return 1;
			}
				
			modbus_holding_regs[address] = value;
			return 0;
}


//uint8_t moddbus get holding register, uint16_t adress uint16_t* buffer
//uint8_t moddbus set holding register, uint16_t adress uint16_t buffer
void modbus_parse(uint8_t* buffer, uint16_t length){ //todo device id 0 ise yine dönsün, crc check yap
	uint16_t write_adr,write_data;	
	if (buffer[0] != MODBUS_DEVICE_ID && buffer[0] != 0) return;
		modbusCRC = 0xFFFF;
    for (uint16_t i = 0; i < length - 2; i++) {
        Petit_CRC16(buffer[i], &modbusCRC);
    }
    uint16_t incoming_crc = buffer[length - 2] | (buffer[length - 1] << 8); // ingilizce
    
    if (modbusCRC != incoming_crc) {
        return; 
			
    }

		uint8_t raw_function = buffer[1];
		functionCode_t function_code = (functionCode_t)raw_function;
	
	
		switch (function_code) {
    case MB_FUNC_READ_HOLDING_REGISTERS: 
				uint16_t str_adr = (buffer[2] << 8) | buffer[3];
				uint16_t quant   = (buffer[4] << 8) | buffer[5];
				if ((str_adr + quant) > REG_COUNT) 
        {
						modbus_send_exception(raw_function, 0x02);
            break;
        }
				modbus_tx_buffer[0] = MODBUS_DEVICE_ID;
				modbus_tx_buffer[1] = 0x03;
				modbus_tx_buffer[2] = quant * 2;
				modbus_tx_index = 3;
				for (int i = 0; i < quant; i++) 
        {
						
            uint16_t current_val = modbus_holding_regs[str_adr + i];
            
            modbus_tx_buffer[modbus_tx_index] = (current_val >> 8) & 0xFF; 
            modbus_tx_index++;
            
            modbus_tx_buffer[modbus_tx_index] = current_val & 0xFF;        
            modbus_tx_index++;
        }
				modbus_send_with_crc(modbus_tx_buffer,modbus_tx_index);
				
        break;
    case MB_FUNC_WRITE_SINGLE_REGISTER:
				write_adr = (buffer[2] << 8) | buffer[3];
				write_data = (buffer[4] << 8) | buffer[5];
		
				if (write_adr >= REG_COUNT){
					modbus_send_exception(raw_function, 0x02);
				break;
				}

				modbus_holding_regs[write_adr] = write_data;
				//tx buffer kullan
				for(uint8_t i=0;i < length;i++){
						modbus_tx_buffer[i] = buffer[i];
						
				}
				modbus_tx_index = length;
				modbus_send_with_crc(modbus_tx_buffer,modbus_tx_index);
		
        break;
				
		case MB_FUNC_WRITE_MULTIPLE_REGISTERS:
				write_adr = (buffer[2] << 8) | buffer[3];
				uint16_t count = (buffer[4] << 8) | buffer[5];
				if (write_adr + count >= REG_COUNT){
					modbus_send_exception(raw_function, 0x02);
				break;
				}
				
			for(uint16_t i = 0; i< count; i++){
					write_data = buffer[7+(i*2)] << 8 | buffer[7+(i*2)+1];
					modbus_holding_regs[write_adr] = write_data;
					write_adr++;
				
				}
				modbus_tx_buffer[0] = MODBUS_DEVICE_ID;
				modbus_tx_buffer[1] = 0x10;
				modbus_tx_buffer[2] = buffer[2];
				modbus_tx_buffer[3] = buffer[3];
				modbus_tx_buffer[4] = buffer[4];
				modbus_tx_buffer[5] = buffer[5];
				modbus_tx_index = 6;
				modbus_send_with_crc(modbus_tx_buffer, modbus_tx_index);
				
		default:
			modbus_send_exception(raw_function, 0x01);
			break;
}


}

void modbus_read_to_rx_buffer(uint8_t input){
		if(modbus_packet_ready == 0) 
					{
							if(modbus_rx_index < MODBUS_BUFFER_SIZE) {
									modbus_rx_buffer[modbus_rx_index] = input;
									modbus_rx_index++;
							}
							
							modbus_timer = 0; 
					}

}

void modbus_flag_check(){
		if(modbus_packet_ready==1){
					modbus_parse(modbus_rx_buffer,modbus_rx_index);				
					modbus_rx_index = 0;
					modbus_timer= 0;
					modbus_packet_ready= 0;
	}
		if(modbus_holding_regs[73] == 0x37){
				for(uint16_t i = 0;i<8;i++){
						
						rgb_cont_modbus_set(i,(uint8_t)modbus_holding_regs[led_reg_str+(i*4)],(uint8_t)modbus_holding_regs[led_reg_str+(i*4)+1],(uint8_t)modbus_holding_regs[led_reg_str+(i*4)+2],(uint8_t)modbus_holding_regs[led_reg_str+(i*4)+3]);
				
				}
				
				rgb_cont_update();
				modbus_holding_regs[73] = 0;
			}
		
			if(modbus_holding_regs[9] != 0){
					
					flash_single_write(DATA_FLASH_BASE, modbus_holding_regs[9]);
					modbus_holding_regs[9] = 0;
			}
			if(modbus_holding_regs[10] == 0x1){
						modbus_holding_regs[11] = FMC_Read(DATA_FLASH_BASE);
						modbus_holding_regs[10] ^= 1;
			}
			
			if(modbus_holding_regs[13] == 1){
					modbus_holding_regs[13] ^= 1;
					 SYS->IPRST0 = SYS_IPRST0_CHIPRST_Msk;
					
			}
		
}

void modbus_soft_timer_check(){
			if((modbus_rx_index >0) && (modbus_packet_ready == 0)){
				modbus_timer++;
				if(modbus_timer>=MODBUS_TIMEOUT_MS){
				
					modbus_packet_ready=1;
				
				}
			}

}



void modbus_update_led_reg(uint8_t channel, uint8_t r, uint8_t g, uint8_t b, uint8_t brightness){
	
			modbus_holding_regs[led_reg_str+(channel*4)] = r;
			modbus_holding_regs[led_reg_str+(channel*4)+1] = g;
			modbus_holding_regs[led_reg_str+(channel*4)+2] = b;
			modbus_holding_regs[led_reg_str+(channel*4)+3] = brightness;
			

				
}


void modbus_rgb_init(){
	for(uint8_t i = 0;i<8;i++){
			modbus_holding_regs[led_reg_str+(i*4)] = 255;
			modbus_holding_regs[led_reg_str+(i*4)+1] = 0;
			modbus_holding_regs[led_reg_str+(i*4)+2] = 0;
			modbus_holding_regs[led_reg_str+(i*4)+3] = 100;
	}
}
