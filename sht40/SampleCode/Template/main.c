#include "M031Series.h"
#include "sht40.h"
#include "sht40_m031_iface.h"
#include "sht40_modbus.h"
#include "myModBus.h"
#include "modbusSoft.h"
#include "modbusConfig.h"

static sht40_handle_t g_sensor;
static volatile uint32_t s_sys_ms = 0;

/* ---- ISR'lar ---- */

void TMR0_IRQHandler(void)
{
    if (TIMER_GetIntFlag(TIMER0) == 1) {
        TIMER_ClearIntFlag(TIMER0);

        s_sys_ms++;
        modbus_timer_check();
    }
}

void UART02_IRQHandler(void)
{
    if (UART0->INTSTS & (UART_INTSTS_RDAINT_Msk | UART_INTSTS_RXTOINT_Msk)) {
        while (!UART_GET_RX_EMPTY(UART0)) {
            modbus_read((uint8_t)UART_READ(UART0));
        }
    }
}

/* ---- Modbus + RS485 init ---- */

void modbus_init(void)
{
    SYS_UnlockReg();

    /* UART0 clock from HIRC */
    CLK_EnableModuleClock(UART0_MODULE);
    CLK_SetModuleClock(UART0_MODULE,
                       CLK_CLKSEL1_UART0SEL_HIRC,
                       CLK_CLKDIV0_UART0(1));

    /* Pin mux per schematic:
     *   PF.2 = UART0_RXD (RS485_RX)
     *   PF.3 = UART0_TXD (RS485_TX)
     *   PF.4 = GPIO      (RS485_EN)
     */
    SYS->GPF_MFPL = (SYS->GPF_MFPL
                    & ~(SYS_GPF_MFPL_PF2MFP_Msk
                      | SYS_GPF_MFPL_PF3MFP_Msk
                      | SYS_GPF_MFPL_PF4MFP_Msk))
                    |  (SYS_GPF_MFPL_PF2MFP_UART0_RXD
                    |   SYS_GPF_MFPL_PF3MFP_UART0_TXD
                    |   SYS_GPF_MFPL_PF4MFP_GPIO);

    GPIO_SetMode(PF, BIT4, GPIO_MODE_OUTPUT);
    RS485_EN = 0;   /* RX mode by default */

    SYS_LockReg();

    UART_Open(UART0, MODBUS_BAUD_RATE);
    UART_EnableInt(UART0, UART_INTEN_RDAIEN_Msk | UART_INTEN_RXTOIEN_Msk);
    NVIC_EnableIRQ(UART02_IRQn);
}

/* ---- TIMER0 init: 1 kHz tick ---- */

static void timer0_init(void)
{
    SYS_UnlockReg();

    CLK_SetModuleClock(TMR0_MODULE, CLK_CLKSEL1_TMR0SEL_HIRC, 0);
    CLK_EnableModuleClock(TMR0_MODULE);

    SYS_LockReg();

    TIMER_Open(TIMER0, TIMER_PERIODIC_MODE, 1000);   /* 1000 Hz = 1 ms */
    TIMER_EnableInt(TIMER0);
    NVIC_EnableIRQ(TMR0_IRQn);
    TIMER_Start(TIMER0);
}

/* ---- System clock ---- */

static void system_init(void)
{
    SYS_UnlockReg();

    CLK_EnableXtalRC(CLK_PWRCTL_HIRCEN_Msk);
    CLK_WaitClockReady(CLK_STATUS_HIRCSTB_Msk);
    CLK_SetHCLK(CLK_CLKSEL0_HCLKSEL_HIRC, CLK_CLKDIV0_HCLK(1));
    SystemCoreClockUpdate();

    SYS_LockReg();
}

/* ---- Main ---- */

int main(void)
{
    /* 1) Sistem clock */
    system_init();

    /* 2) Modbus register'larini default'a çek */
    modbus_soft_init(MODBUS_DEVICE_ID);

    /* 3) Modbus UART + RS485 + interrupt */
    modbus_init();

    /* 4) TIMER0 1ms tick — Modbus frame timeout için */
    timer0_init();

    /* 5) SHT40 init */
    sht40_m031_bind(&g_sensor);
    int8_t err = sht40_init(&g_sensor);
    if (err == 0) {
        sht40_modbus_publish_serial(&g_sensor);
    } else {
        modbus_set_holding_register(MB_INDEX_SHT40_STATUS, (uint16_t)(-err));
    }

    uint32_t last_measure_ms = 0;

    while (1) {
        modbus_flag_check();

        if ((s_sys_ms - last_measure_ms) >= 1000U) {
            last_measure_ms = s_sys_ms;
            sht40_modbus_update(&g_sensor);
        }
    }
}