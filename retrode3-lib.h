// Library to access retrode3 slots and devices
// (C) 2025-26 by H. N. Schaller (hns@goldelico.com) - licenced under GPL V3

#ifndef RETRODE_LIB_H
#define RETRODE_LIB_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* NOTES:
 * - Mega Drive uses 24-bit byte addressing.
 * - Driver reads/writes full words where possible.
 *
 * - WARNING: using MD_MODE_TIME (addr 0xa13001) for Sonic 3 FRAM is glitchy.
 *   - Timing is imprecise.
 *   - Pure reads can corrupt/lose data!
 *   - What you should do instead: Use MD_MODE_ENSRAM instead (address is ignored).
 *   - Exception: MD_MODE_ENSRAM does NOT enable standard RAM Carts.
 *   - You should know from ROM checksum if it is a Sonic 3 Cart or not.
 */

#define MD_MODE_SIMPLE_BUS	MD_MODE_ROM	// default read/write

#define MD_MODE_ROM		0	// default read/write
#define MD_MODE_P10		1	// with 10 toggle pulses on CLK
#define MD_MODE_P1		2	// with 1 toggle pulse on CLK
#define MD_MODE_TIME		3	// address with TIME impulse and read with OE and write data with WE
#define MD_MODE_FLASH		4	// to be determined
#define MD_MODE_ENSRAM		5	// write D0 with TIME impulse (address ignored) but neither OE nor WE - switches to FRAM mode
#define MD_MODE_EEPMODE		6	// ? (mode to access EEPROM in some i2c usage pattern of the bus)
#define MD_MODE_SRAM_LATCH	7	// ordinary SRAM mapper latch; read at 0 returns software state
#define MD_MODE_SRAM_WRITE	8	// bounded SRAM data write, same open as latch

int md_open(void);		/* select MD slot */
int md_close(void);		/* deselect MD slot */
int md_read(uint32_t addr, void *buf, uint32_t size, int mode);
int md_write(uint32_t addr, void *buf, uint32_t size, int mode);
int md_set_voltage(unsigned int mV);	/* set cart voltage 3300 or 5000 */
int md_set_mapper(unsigned int version, unsigned int reg, int val);	/* set mapper register (do not use for Sonic3 FRAM); version=74161 or 74259 */
/* register values */
#define MD_MAPPER_ENABLE	0
#define MD_MAPPER_A22		1
#define MD_MAPPER_LED1		2
#define MD_MAPPER_LED2		3
int md_enablefram(int enable);	/* set Sonic3 FRAM mapper */

#define NES_MODE_PRG		10	// CPU ROM: D0..D7
#define NES_MODE_CHR		11	// PPU ROM: D8..D15
#define NES_MODE_CHR_M2		12
#define NES_MODE_MMC5_SRAM	13 	// CPU ROM: D0..D7
#define NES_MODE_REG		14	// xE000/0xF000
#define NES_MODE_RAM		15	// CPU RAM:
#define NES_MODE_WRAM		16	// CART RAM: D0..D7
#define NES_MODE_PRG_PULSE	17	// CPU ROM / mapper M2 pulse train
#define NES_MODE_CHR_PULSE	18	// PPU ROM M2 pulse train, read only
#define NES_MODE_ADDR_STROBE	19	// mapper 59 address-only write

int nes_open(void);		/* select MD slot */
int nes_close(void);		/* deselect MD slot */
int nes_soft_reset(void); /* explicit M2 reset stimulus, no ROM/RAM write */
int nes_read(uint16_t addr, void *buf, uint16_t size, int mode);
int nes_write(uint16_t addr, void *buf, uint16_t size, int mode);

#define SNES_MODE_REGULAR	0
#define SNES_MODE_HIROM		9
#define SNES_MODE_SRAM_LO	30
#define SNES_MODE_SRAM_HI	31

int snes_open(void);		/* select MD slot */
int snes_close(void);		/* deselect MD slot */
int snes_read(uint8_t bank, uint16_t addr, void *buf, uint16_t size, int mode);
int snes_write(uint8_t bank, uint16_t addr, void *buf, uint16_t size, int mode);

int snes_cic(void /* to be defined */);		/* CIC operations - not implemented */
int snes_clk_set_frequency(unsigned int channel, unsigned int Hz);	/* channel=0/1, use 0Hz to turn off */

#ifdef __cplusplus
}
#endif

#endif // !RETRODE_LIB_H
