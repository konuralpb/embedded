#include "rgb.h"
#include "NuMicro.h"

static unsigned long int bitflip(unsigned char b);

void rgbInit(void)
{
		SPI_Open(SPI0, SPI_MASTER, SPI_MODE_0, 8, 2500000);
		
	/* Configure SPI0 as a master, clock idle low, 32-bit transaction, drive output on falling clock edge and latch input on rising edge. */
		//SPI0->CTL = SPI_MASTER | SPI_MODE_0 | SPI_CTL_TXNEG_Msk | SPI_CTL_SPIEN_Msk | (8 << 8);

    /* Enable the automatic hardware slave select function. Select the SS pin and configure as low-active. */
		//SPI0->SSCTL = SPI_SSCTL_AUTOSS_Msk | SPI_SSCTL_SS_Msk;

    /* Set IP clock divider. SPI clock rate = f_PCLK0 / (5+1) */
		//SPI0->CLKDIV = (SPI0->CLKDIV & (~SPI_CLKDIV_DIVIDER_Msk)) | (19 << SPI_CLKDIV_DIVIDER_Pos);
	
		SPI_DisableAutoSS(SPI0);
		SPI_SET_MSB_FIRST(SPI0);
}

void rgbSend(rgbLed_t* led, uint8_t brightness) 
{
    int j;
    long int val;
    float temp;
    
	// TODO: add brightness option
    temp = (float)brightness / 100;
    led->r *= temp;
    led->g *= temp;
    led->b *= temp;

    // the WS2812 wants bits in the order of:
    // GGGGGGGGRRRRRRRRBBBBBBBB
    // but I want to work in the opposite order. so i'm going to flip
    // the bits around and do some shifting so my order is
    // BBBBBBBBRRRRRRRRGGGGGGGG
    // with the most significant bit on the far right. so the RGB value
    // of 128 64 32, which normally would be:
    // R : 0b10000000
    // G : 0b01000000
    // B : 0b00100000
    // will become:
    // BBBBBBBBRRRRRRRRGGGGGGGG
    // 000001000000000100000010
    val = (bitflip(led->b) << 16) + (bitflip(led->r) << 8) + (bitflip(led->g));
		
		uint8_t rgb_data[1];
    // now begin shifting them over one at a time
    for(j = 0; j < 24; j++) {
        // depending on if the currently viewed bit is 1 or 0
        // the pin will stay high for different times

        if ((val & 1 ) == 1) 
				{
					rgb_data[0] = 0b11111;//0b1111;//0b110;
        } else {
           rgb_data[0] = 0b100;//0b001;//0b100;
        }
        
        // and then right shift to get the next bit
        val = val >> (unsigned char)1;
				
				//SPI_SET_SS_HIGH(SPI0);
				while(SPI_IS_BUSY(SPI0));
				SPI_WRITE_TX(SPI0, rgb_data[0]);
				/*
				__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");
				__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");
				__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");
				__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");
				__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");__ASM("NOP");
				*/
    }
}

// reverse the bits in a char
static unsigned long int bitflip(unsigned char b) 
{
   b = (b & 0xF0) >> 4 | (b & 0x0F) << 4;
   b = (b & 0xCC) >> 2 | (b & 0x33) << 2;
   b = (b & 0xAA) >> 1 | (b & 0x55) << 1;
   return (unsigned long int)b;
}