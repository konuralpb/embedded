/******************************************************************************
 * @file     main.c
 * @version  V1.00
 * @brief    A project template for M031 MCU.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (C) 2017 Nuvoton Technology Corp. All rights reserved.
*****************************************************************************/
#include <stdio.h>
#include "NuMicro.h"
#include "config.h"
#include "rgb.h"
#include "myLib.h"
#include "myModBus.h"
#include "modbusSoft.h"
#include 	"flash.h"

void TMR0_IRQHandler(void){
		if(TIMER_GetIntFlag(TIMER0) == 1){
				TIMER_ClearIntFlag(TIMER0);
				tmr0_INT();
			
			
		}
}
void UART_TEST(){
		 if(UART_GET_INT_FLAG(UART0, UART_INTSTS_RDAINT_Msk)) 
    {
        while(UART_IS_RX_READY(UART0)) 
        {
						modbus_read(UART_READ(UART0));
        }
    }

		if (UART_GET_INT_FLAG(UART2, UART_INTSTS_RDAINT_Msk))
		{
			while(UART_IS_RX_READY(UART2)){
					uart2_INT();
			}
		}
		


}

void UART02_IRQHandler(void)
{
    UART_TEST();
}



void SYS_Init(void)
{
    /* Unlock protected registers */
    SYS_UnlockReg();

    /* Enable HIRC clock (Internal RC 48MHz) */
    CLK_EnableXtalRC(CLK_PWRCTL_HIRCEN_Msk);

    /* Wait for HIRC clock ready */
    CLK_WaitClockReady(CLK_STATUS_HIRCSTB_Msk);


    CLK_SetHCLK(CLK_CLKSEL0_HCLKSEL_HIRC, CLK_CLKDIV0_HCLK(1));

		 
    CLK_SetModuleClock(UART2_MODULE, CLK_CLKSEL3_UART2SEL_HIRC, CLK_CLKDIV4_UART2(1));
		CLK_EnableModuleClock(UART2_MODULE);
	
		CLK_SetModuleClock(UART0_MODULE, CLK_CLKSEL1_UART0SEL_HIRC, 0);
		CLK_EnableModuleClock(UART0_MODULE);
	
		

		CLK_SetModuleClock(TMR0_MODULE, CLK_CLKSEL1_TMR0SEL_HIRC, 0);
		CLK_EnableModuleClock(TMR0_MODULE);
	
		CLK_SetModuleClock(SPI0_MODULE, CLK_CLKSEL2_SPI0SEL_HIRC, 0);
		CLK_EnableModuleClock(SPI0_MODULE);


		
		SYS->GPB_MFPH |= /*SYS_GPB_MFPH_PB15MFP_SPI0_SS |*/ SYS_GPB_MFPH_PB14MFP_SPI0_CLK | SYS_GPB_MFPH_PB13MFP_SPI0_MISO | SYS_GPB_MFPH_PB12MFP_SPI0_MOSI;


    /* Update System Core Clock */
    SystemCoreClockUpdate();

    /* Set PB multi-function pins for UART0 RXD=PB.12 and TXD=PB.13 RX C0 TX C1 */
    SYS->GPC_MFPL = (SYS->GPC_MFPL & ~(SYS_GPC_MFPL_PC0MFP_Msk | SYS_GPC_MFPL_PC1MFP_Msk))    |       \
                    (SYS_GPC_MFPL_PC0MFP_UART2_RXD | SYS_GPC_MFPL_PC1MFP_UART2_TXD);


		SYS->GPA_MFPL = (SYS->GPA_MFPL & ~(SYS_GPA_MFPL_PA4MFP_Msk | SYS_GPA_MFPL_PA5MFP_Msk)) |  //UART5 
												(SYS_GPA_MFPL_PA4MFP_UART0_RXD | SYS_GPA_MFPL_PA5MFP_UART0_TXD);
										
										
    /* Lock protected registers */
    SYS_LockReg();
}


	
int main()
	{
		
    SYS_Init();
		SYS_ResetModule(UART2_RST);
		
    UART_Open(UART2, 115200);
		UART_Open(UART0, 9600);
		UART_EnableInt(UART0, UART_INTEN_RDAIEN_Msk);
		GPIO_SetMode(PC, BIT6, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PC, BIT7, GPIO_MODE_OUTPUT);
		GPIO_SetMode(PA, BIT7, GPIO_MODE_INPUT);

		/*GPIO_SetMode(PA, BIT15, GPIO_MODE_INPUT);	
			GPIO_SetMode(PA, BIT14, GPIO_MODE_INPUT);
			GPIO_SetMode(PA, BIT13, GPIO_MODE_INPUT);
			GPIO_SetMode(PA, BIT12, GPIO_MODE_INPUT);
			GPIO_SetMode(PD, BIT0, GPIO_MODE_INPUT);
			GPIO_SetMode(PA, BIT1, GPIO_MODE_INPUT);
			GPIO_SetMode(PA, BIT15, GPIO_MODE_INPUT);
			GPIO_SetMode(PA, BIT15, GPIO_MODE_INPUT);
		*/
		
		GPIO_SetMode(PC, BIT14, GPIO_MODE_INPUT);
		GPIO_SetMode(PB, BIT15, GPIO_MODE_INPUT);
		GPIO_SetMode(PA, BIT3, GPIO_MODE_OUTPUT);//rs485 en
		
		TIMER_Open(TIMER0, TIMER_PERIODIC_MODE, 1000);
    TIMER_EnableInt(TIMER0);
		UART_ENABLE_INT(UART2, UART_INTEN_RDAIEN_Msk);
		NVIC_SetPriority(UART02_IRQn, 4);	
		NVIC_EnableIRQ(TMR0_IRQn);
		NVIC_EnableIRQ(UART02_IRQn);
	
		TIMER_Start(TIMER0);
		
		relay_init();
		modbus_hw_init();
		modbus_soft_init(MODBUS_DEVICE_ID);
		rgb_cont_init();
		flash_init();

		
	while(1){
			main_loop();
	}
		
}


