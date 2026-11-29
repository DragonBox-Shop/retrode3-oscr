# NES timing and bus audit — stage 1: shared primitives

Pinned sources: OSCR `e5a08326dfc8fff67193f7fc5a7bc36b5282b28c`,
Retrode3 OSCR `2c64263b64685dd7154e67ec6784802e34cce7ec`,
kernel develop `3c6237d321f12a914c4dbe0ab0f749e8911393d1`.
Experimental kernel fix: [cfc284e](https://github.com/DragonBox-Shop/retrode3-kernel/commit/cfc284e92697af549fd79d9c9761944f905489a0).
Target DT: lx16-retrode-2.9.5.dts and lx16+retrode3.dtsi.
This is source review, not a measured electrical qualification.

## Shared primitive matrix

| Primitive | Pinned upstream | Current kernel/HAL | Status and next gate |
|---|---|---|---|
| CPU PRG read | M2 high, /ROMSEL deselect before address, 1 us settle | Fast and legacy broadly match; read_half additionally pulses shared /RD | Verify cartridge-side PPU /RD and bridge routing; do not remove blindly |
| PPU CHR read | M2 stays high; /ROMSEL high; single /RD pulse | Develop clocks M2 per byte; inconsistent raw/logical /RD | Isolated kernel fix; build and CRC/analyzer pending |
| Ordinary CPU mapper write | M2 low setup, high select, 1 us hold, low then deselect, read idle | Tight path only for address allowlist; other addresses use sleeping legacy path | Audit each family/address, including max M2-low and ROMSEL skew |
| Short M2 write | Preserve idle high between operations | Qualified PA31/PB8/PC26 MMIO, 100 ns nominal setup, no IRQ within edges | Existing SMD133 hardware history does not qualify every address/family |
| MMC1 serial / register strobe | Five bits, E000 uses short PORTF strobe | MMC1 ROM-only HAL uses ordinary PRG write; explicit NES_REG only approved for 67/75 | Battery-backed MMC1 remains blocked; measure skew, no assumption of 33 ns |
| PPU CHR write | M2 low, /RD inactive, /WR pulse, data released | Legacy /RD logical inversion can overlap /WR | Isolated fix; mapper 195/253 overlay only after electrical test |
| CHR_M2 | One M2 low/high per byte (45) | Native mode 12 with legacy fallback on develop | Isolated fix rejects fallback; measure exact count |
| PRG/CHR pulse train | Eight M2 cycles per sample; two groups of eight on write | Modes 17/18, nominal 250 ns half-period, per-byte IRQ exclusion | Verify preparatory and final edges, ROMSEL and address hold; not measured |
| Address-only strobe | Special mapper 59 sequence | Mode 19 separate path | Verify no extra M2 transitions and safe conflict data |
| Reset | Upstream board-dependent reset sequencing | Experimental M2-low 100 ms ioctl, presence epoch check, recovery sleep | Kernel build/physical reset response pending; mapper 60/233 CRC |
| Slot selection / block boundary | AVR direct continuous bus | 512-byte Linux reads, select/deselect per syscall, shared bus | Measure cartridge-side M2 and strobes during inter-block gaps, cancellation and competing activity |

## Electrical review notes

DT descriptors: PB7 OE/RD active-low, PB8 CPU R/W active-low,
PB9 PPU /WR active-low, PC26 M2 active-low; PA31 is the physical
ROMSEL via A15 translation. Kernel comments on PHI2_HI/LOW contradict
physical active-low descriptor translation. Raw set_bus_bit bypasses
inversion; gpiod_set_value does not. CPU data lane PA8..15,
PPU PA16..23. Verify adapter-side inversion and slot CE gating on
hardware, not just processor pins.

The non-pincontrol AVR NES.h macros operate on PORTF, PORTK and DDRK.
The pincontrol variant has the same logical signal ordering for the
normal reads. Exact firmware board configuration and instruction-cycle
timing still require review; nominal delays are not measured pulses.

## Family audit queue (not completion counts)

- Discrete bus-conflict boards: UxROM/CNROM/AxROM and derived latches.
  Verify current-bank conflict scans, address masks and extra reads.
- MMC1 / MMC3 / outer MMC3 and SMD133: per-register dispatch and idle,
  SRAM suppression, long-low intervals on non-allowlisted addresses.
- MMC2/4 and CHR latch families: no unintended read or M2 events.
- Expansion/WRAM-register families (MMC5, FME7, VRC, Namco, multicarts):
  verify ROMSEL stays high below 8000, no SRAM writes, per-address policy.
- Pulse/reset/address-only families: 45, 57, 59, 60, 226, 233, 237,
  289, 314, 332. Compare complete ordered traces.
- CHR overlay families: 195/252/253; confirm side-effect and CRC gates.
  Mapper 29 and 74 stay blocked.

Next: family-specific matrix generated from exact profile list and
upstream cases, HAL trace comparisons, native CI, then representative
hardware tests. No kernel develop/master update from this audit.
