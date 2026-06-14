/* platform/uart_debug.c */
#include "M031Series.h"
#include <stdio.h>

#define DEBUG_UART          UART0
#define DEBUG_UART_MODULE   UART0_MODULE
#define DEBUG_UART_BAUD     115200U

#define RS485_EN_HIGH()     (PF4 = 1)
#define RS485_EN_LOW()      (PF4 = 0)

void uart_debug_init(void)
{
    SYS_UnlockReg();

    CLK_EnableModuleClock(DEBUG_UART_MODULE);
    CLK_SetModuleClock(DEBUG_UART_MODULE,
                       CLK_CLKSEL1_UART0SEL_HIRC,
                       CLK_CLKDIV0_UART0(1));

    SYS->GPF_MFPL = (SYS->GPF_MFPL
                    & ~(SYS_GPF_MFPL_PF2MFP_Msk
                      | SYS_GPF_MFPL_PF3MFP_Msk
                      | SYS_GPF_MFPL_PF4MFP_Msk))
                    |  (SYS_GPF_MFPL_PF2MFP_UART0_RXD
                    |   SYS_GPF_MFPL_PF3MFP_UART0_TXD
                    |   SYS_GPF_MFPL_PF4MFP_GPIO);

    GPIO_SetMode(PF, BIT4, GPIO_MODE_OUTPUT);
    RS485_EN_LOW();

    SYS_LockReg();

    UART_Open(DEBUG_UART, DEBUG_UART_BAUD);
}

static void rs485_putc(uint8_t ch)
{
    RS485_EN_HIGH();

    while (UART_IS_TX_FULL(DEBUG_UART)) { }
    UART_WRITE(DEBUG_UART, ch);

    while ((DEBUG_UART->FIFOSTS & UART_FIFOSTS_TXEMPTYF_Msk) == 0) { }

    RS485_EN_LOW();
}

/* ---------- $Sub$$ ile fputc'i override et ----------
 * retarget.c'deki fputc çagrilmaz, biz onun yerine geçeriz.
 * retarget.c hiç degismez, build'den çikarilmaz.
 */
#if defined(__ARMCC_VERSION)

int $Sub$$fputc(int ch, FILE *f)
{
    (void)f;
    if (ch == '\n') {
        rs485_putc('\r');
    }
    rs485_putc((uint8_t)ch);
    return ch;
}

#endif