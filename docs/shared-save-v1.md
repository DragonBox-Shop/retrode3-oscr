# Shared cartridge save support: first read-only contract

Status: shared CLI read_save host and production MegaDrive save export.
Web read_save integration is implemented separately. Direct SRAM and
identified Sonic3 FRAM await physical tests; no Save writes are exposed.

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
  Direct SRAM with no ROM overlap uses no mapper writes; overlapping
  ROM/SRAM windows are not yet supported (separate register review).
  Sonic3 retail EU/US/JP-KR ROM identities 6A632503/9BC192CE/F4951D1F
  (MAME/No-Intro) use the existing MD_MODE_ENSRAM TIME-only latch and
  Pulse10 reads of the 512-byte FM1208S. Never use MD_MODE_TIME for FRAM.
  The full ROM CRC is checked once per save job, before any latch pulse;
  header identity and kernel per-open cartridge epoch are checked across
  both passes. Always restore the latch. Requires updated kernel develop
  with MD mode5 status-only reads and presence checks. Do not remove a
  cartridge during save reads; polling cannot prove sub-poll hotplug.
  Both paths are software-tested, not yet hardware-qualified.
* SNES: ordinary LoROM/HiROM SRAM first, use pinned upstream geometry
  and bank read routines. Enhanced chips are separate cases.
* NES: StarTropics / MMC6 (mapper 4.1), known 256 KiB PRG / 256 KiB
  CHR, 1 KiB battery-backed SRAM. Review pinned source and physical
  register strobes; both 512-byte halves must be read with write
  permission disabled. Only then enable ROM/save reads for this layout.
  Existing MMC1 and other battery restrictions remain unchanged.

Write Save is a later separately reviewed extension. Do not expose a
write callback in this read-only ABI. EEPROM and special mappers are
not silently treated as SRAM. FRAM has a distinct save kind. When write support is added, require
exact compatible cartridge/geometry, backup, readback comparison and
explicit failure on incomplete writes. No change to master until
hardware tests pass.

Build: test-core-save-abi compiles the new public header and exercises
metadata bounds in C and C++. This target is included in the common
core registry regression suite. It tests no hardware.
