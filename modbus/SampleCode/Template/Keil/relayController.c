#include "config.h"
#include "NuMicro.h"
#include "relayController.h"
#include <stdio.h>
#include 	"myLib.h"

volatile uint8_t relay_active[RELAY_CH_MAX] = {0}; 
volatile uint32_t relay_start_time[RELAY_CH_MAX] = {0};
volatile uint8_t relay_feedbacks[RELAY_CH_MAX] = {};

volatile uint8_t relay_pin_vals[RELAY_CH_MAX] = {};
volatile uint8_t relay_counter[RELAY_CH_MAX] = {};

volatile uint32_t last_read_time =0;
	
	volatile uint32_t *relay_on_pins[RELAY_CH_MAX] = {
	&RLY1_ON_PIN,
	&RLY2_ON_PIN,
	&RLY3_ON_PIN,
	&RLY4_ON_PIN,
	&RLY5_ON_PIN,
	&RLY6_ON_PIN,
	&RLY7_ON_PIN,
	&RLY8_ON_PIN,
};


volatile uint32_t *relay_off_pins[RELAY_CH_MAX] = {
    &RLY1_OFF_PIN, &RLY2_OFF_PIN, &RLY3_OFF_PIN, &RLY4_OFF_PIN,
    &RLY5_OFF_PIN, &RLY6_OFF_PIN, &RLY7_OFF_PIN, &RLY8_OFF_PIN
};

volatile uint32_t *relay_fb_pins[RELAY_CH_MAX] = {
    &RLY1_FB_PIN, &RLY2_FB_PIN, &RLY3_FB_PIN, &RLY4_FB_PIN,
    &RLY5_FB_PIN, &RLY6_FB_PIN, &RLY7_FB_PIN, &RLY8_FB_PIN
};

void relay_init(){
		GPIO_SetMode(PB, BIT11, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PB, BIT10, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PA, BIT15, GPIO_MODE_INPUT);
		
		PB11=0;
		PB10=0;
    // Relay 2 (PB9, PB8)
    GPIO_SetMode(PB, BIT9, GPIO_MODE_OUTPUT);		// on
    GPIO_SetMode(PB, BIT8, GPIO_MODE_OUTPUT);		// OFF
		GPIO_SetMode(PA, BIT14, GPIO_MODE_INPUT);
    PB9 = 0;
		*relay_off_pins[RELAY_CH_2] = 0;

		// Relay 3 (PB6, PB5)
    GPIO_SetMode(PB, BIT6, GPIO_MODE_OUTPUT);
    GPIO_SetMode(PB, BIT5, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PA, BIT13, GPIO_MODE_INPUT);
    PB6=0;
		PB5=0;
		// Relay 4 (PB4, PB3)
    GPIO_SetMode(PB, BIT4, GPIO_MODE_OUTPUT);
    GPIO_SetMode(PB, BIT3, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PA, BIT12, GPIO_MODE_INPUT);
		PB4=0;
		PB3=0;
    // Relay 5 (PB2, PB1)
    GPIO_SetMode(PB, BIT2, GPIO_MODE_OUTPUT);
    GPIO_SetMode(PB, BIT1, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PD, BIT0, GPIO_MODE_INPUT);
		PB2=0;
		PB1=0;
    // Relay 6 (PB0, PA11)
    GPIO_SetMode(PB, BIT0, GPIO_MODE_OUTPUT);
    GPIO_SetMode(PA, BIT11, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PD, BIT1, GPIO_MODE_INPUT);
		PB0=0;
		PA11=0;
		
    // Relay 7 (PA10, PA9)
    GPIO_SetMode(PA, BIT10, GPIO_MODE_OUTPUT);
    GPIO_SetMode(PA, BIT9, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PD, BIT2, GPIO_MODE_INPUT);
		PA10=0;
		PA9=0;
    // Relay 8 (PA8, PA7)
    GPIO_SetMode(PA, BIT8, GPIO_MODE_OUTPUT);
    GPIO_SetMode(PA, BIT7, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PC, BIT2, GPIO_MODE_INPUT);
		PA8=0;
		PA7=0;

}

void relay_set(relay_channel_t relay, char status) { 
		if(status == 'E') {
			
			*relay_on_pins[relay] = 1;  
			*relay_off_pins[relay] = 0; 

    } 
    else if(status == 'D') {
			*relay_on_pins[relay] = 0;
			*relay_off_pins[relay] = 1; 

    }
			relay_start_time[relay] = get_time();
			relay_active[relay]=1;
}

void relay_feedback(relay_channel_t relay){

	printf("Role %d degeri: %d\n",(relay + 1), relay_feedbacks[relay]);
}

void relay_check(){
		for(int i = 0; i < 8; i++) 
    {
        if(relay_active[i] == 1) 
        {
            if((get_time() - relay_start_time[i]) >= 100) 
            {
                *relay_on_pins[i] = 0;  
                *relay_off_pins[i] = 0; 
                
                relay_active[i] = 0; 
                printf("Role %d islemi tamamlandi.\n", i + 1);
            }
        }
    }

}

void relay_feedback_task(){
		if ((get_time() - last_read_time) >= 10) 
    {
        last_read_time = get_time(); 


        for (int i = 0; i < 8; i++) 
        {

            uint8_t pin_status = *relay_fb_pins[i]; 

            if (pin_status == relay_pin_vals[i]) 
            {
                if (relay_counter[i] < 5) {
                    relay_counter[i]++; 
                }
                
                if (relay_counter[i] == 5) {
                    relay_feedbacks[i] = relay_pin_vals[i]; 
                }
            } 
  
            else 
            {
                relay_pin_vals[i] = pin_status; 
                relay_counter[i] = 0;         
            }
        }
    }


}