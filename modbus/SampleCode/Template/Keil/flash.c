#include "NuMicro.h"
#include "fmc.h"
#include <stdio.h>
#include "flash.h"


void flash_init(){
		set_flash_base(DATA_FLASH_BASE);
		SYS_UnlockReg();	
			FMC_Open();

}
static int set_flash_base(uint32_t FDBA){
		 uint32_t   config[2];

    
    if (FMC_ReadConfig(config, 2) < 0)
    {
        printf("\nRead User Config failed!\n");      
        return -1;                     
    }
		
		if((!(config[0] & 0x1)) && (config[1] == FDBA))
				return 0; // yapilandirilmis zaten
		
		FMC_ENABLE_CFG_UPDATE();
		
		FMC_Erase(FMC_CONFIG_BASE);
		
		if(FDBA == 0xFFFFFFFF)
				config[0] |=  0x1;
		else
				config[0] &= 0x0;
		
		config[1] = FDBA;
		
		if (FMC_WriteConfig(config, 2) < 0)
        return -1;
		
		FMC_DISABLE_CFG_UPDATE();

    if(FDBA == 0xFFFFFFFF)
        printf("\nDisable Data Flash\n");
    else
        printf("\nSet Data Flash base as 0x%x.\n", FDBA);

    if(FDBA != 0xFFFFFFFF)
    {
        /* Perform chip reset to make new User Config take effect */
        SYS->IPRST0 = SYS_IPRST0_CHIPRST_Msk;
    }
    return 0;
}

void flash_single_write(uint32_t adress, uint32_t data){
	
	
			FMC_Write(adress,data);
	

	
	
}
