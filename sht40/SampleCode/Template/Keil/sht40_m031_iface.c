#include "M031Series.h"
#include "sht40_m031_iface.h"

/* ---------- I2C bus configuration ---------- */
#define SHT40_IFACE_I2C        I2C1
#define SHT40_IFACE_I2C_MODULE I2C1_MODULE
#define SHT40_IFACE_I2C_FREQ   400000U   /* 400 kHz Fast-mode */

/* Reference count for shared-bus scenarios.
 * If another driver also brings up I2C1, this prevents
 * double-init / premature shutdown. */
static uint8_t s_i2c1_refcount = 0;

/* ---------- Pin mux ----------
 *   PB.2 = I2C1_SDA  (pin 4, via R18 22R, R16 4.7k pull-up)
 *   PB.3 = I2C1_SCL  (pin 5, via R19 22R, R17 4.7k pull-up)
 */
static void sht40_iface_pin_mux(void)
{
    SYS->GPB_MFPL = (SYS->GPB_MFPL
                    & ~(SYS_GPB_MFPL_PB2MFP_Msk | SYS_GPB_MFPL_PB3MFP_Msk))
                    |  (SYS_GPB_MFPL_PB2MFP_I2C1_SDA
                    |   SYS_GPB_MFPL_PB3MFP_I2C1_SCL);
}

/* ---------- I2C bus lifecycle ---------- */
static void sht40_iface_i2c_init(void)
{
    if (s_i2c1_refcount++ != 0) {
        return;   /* already up, refcount only */
    }

    SYS_UnlockReg();

    CLK_EnableModuleClock(SHT40_IFACE_I2C_MODULE);
    sht40_iface_pin_mux();
    I2C_Open(SHT40_IFACE_I2C, SHT40_IFACE_I2C_FREQ);

    SYS_LockReg();
}

static void sht40_iface_i2c_deinit(void)
{
    if (s_i2c1_refcount == 0) return;          /* nothing to do */
    if (--s_i2c1_refcount != 0) return;        /* others still use it */

    SYS_UnlockReg();

    I2C_Close(SHT40_IFACE_I2C);
    CLK_DisableModuleClock(SHT40_IFACE_I2C_MODULE);

    /* Pins back to GPIO (Hi-Z) — frees them for other use */
    SYS->GPB_MFPL &= ~(SYS_GPB_MFPL_PB2MFP_Msk | SYS_GPB_MFPL_PB3MFP_Msk);

    SYS_LockReg();
}

/* ---------- I2C transactions ---------- */
static int8_t sht40_iface_i2c_write(uint8_t addr, const uint8_t *buf, size_t len)
{
    /* BSP signature is non-const; cast is safe because the BSP only reads */
    uint32_t written = I2C_WriteMultiBytes(SHT40_IFACE_I2C,
                                           addr,
                                           (uint8_t *)buf,
                                           (uint32_t)len);
    return (written == (uint32_t)len) ? 0 : -1;
}

static int8_t sht40_iface_i2c_read(uint8_t addr, uint8_t *buf, size_t len)
{
    uint32_t read = I2C_ReadMultiBytes(SHT40_IFACE_I2C,
                                       addr,
                                       buf,
                                       (uint32_t)len);
    return (read == (uint32_t)len) ? 0 : -1;
}

/* ---------- Delay ---------- */
static void sht40_iface_delay_ms(uint32_t ms)
{
    /* CLK_SysTickDelay takes microseconds; SysTick is 24-bit, so a
     * single call maxes out around 233 ms @ 48 MHz HCLK. Chunk for
     * heater commands (up to 1100 ms). */
    while (ms > 100U) {
        CLK_SysTickDelay(100U * 1000U);
        ms -= 100U;
    }
    if (ms > 0U) {
        CLK_SysTickDelay(ms * 1000U);
    }
}

/* ---------- Public bind function ---------- */
void sht40_m031_bind(sht40_handle_t *dev)
{
    if (!dev) return;

    if (dev->i2c_addr == 0U) {
        dev->i2c_addr = SHT40_I2C_ADDR;
    }

    dev->i2c_write  = sht40_iface_i2c_write;
    dev->i2c_read   = sht40_iface_i2c_read;
    dev->i2c_init   = sht40_iface_i2c_init;
    dev->i2c_deinit = sht40_iface_i2c_deinit;
    dev->delay_ms   = sht40_iface_delay_ms;
}