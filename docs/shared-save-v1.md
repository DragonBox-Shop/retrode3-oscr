# Shared cartridge save support: first read-only contract

Status: ABI and shared CLI read_save host implemented. Only the native
mock fixture exports save operations; no production core or Web save
control is enabled. ROM and Flash contracts remain unchanged.

## Common host

Use the optional core_save_v1.h ABI with the existing v3 cartridge
selection, common hardware scope, bus lock and host IO callbacks.
The read_save command asks the core for an approved exact save plan,
reads precisely that many packed bytes twice into bounded buffers and
publishes a temporary file only after exact size and repeat-read comparison. Report CRC32, byte count and whether the two
reads agreed; never label a save as database-verified. No overwrite
of an existing save by default. Keep the device session from plan
through both reads; abort on removal, cancellation, short I/O or
mismatched content. Core must restore any mapper/enable changes.

Discovery is metadata-only. Probe can report save geometry separately
from read_supported/write_supported. A battery flag, SRAM header or
database entry is not itself a hardware permission. Unknown or
ambiguous save layouts stay blocked. No custom per-system web helper,
separate executable, or manual kernel toggle. Use the normal Debian
package and shared CLI.

## Planned core order

* MegaDrive: existing mdsave header geometry and packed odd/even or
  both-byte layouts. Generated first pass of pinned readSram now uses
  exact word count, bounded last block, packed host output and cancel.
  Offline tests cover odd/even/both, short tails and bounds. Still no
  runtime export: ordinary SRAM mapping and Sonic3 FRAM mode differ in
  the kernel; review safe enable/disable, bus protection, cartridge
  identity and removal before wiring the generated reader to hardware.
* SNES: ordinary LoROM/HiROM SRAM first, use pinned upstream geometry
  and bank read routines. Enhanced chips are separate cases.
* NES: StarTropics / MMC6 (mapper 4.1), known 256 KiB PRG / 256 KiB
  CHR, 1 KiB battery-backed SRAM. Review pinned source and physical
  register strobes; both 512-byte halves must be read with write
  permission disabled. Only then enable ROM/save reads for this layout.
  Existing MMC1 and other battery restrictions remain unchanged.

Write Save is a later separately reviewed extension. Do not expose a
write callback in this read-only ABI. EEPROM, FRAM and special mappers
are not silently treated as SRAM. When write support is added, require
exact compatible cartridge/geometry, backup, readback comparison and
explicit failure on incomplete writes. No change to master until
hardware tests pass.

Build: test-core-save-abi compiles the new public header and exercises
metadata bounds in C and C++. This target is included in the common
core registry regression suite. It tests no hardware.
