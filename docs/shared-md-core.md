# MegaDrive stage-1 dynamic OSCR core in the common Retrode3 CLI

**Branch:** `feature/shared-md-core`. **Draft PR:** #6, stacked on
`feature/shared-core-host` PR #5. No master merge or live OS install.

## Scope and trust boundary

- The generated, pinned original Sanni OSCR `MegaDrive::readWord()`
  and `copyToRomName()` remain in `oscr_md_core.cpp`; the generator
  rejects upstream GPIO/timing changes and never edits the submodule.
- The **same** C++11 implementation `oscr_md_stage1.cpp` provides
  the header probe and safe ROM-block streaming to the legacy hardware
  acceptance CLI and dynamically loaded `md.so` adapter.
- Only standard direct-mapped MegaDrive ROMs, 512 bytes to **4 MiB**.
  Rejected: 32X, SVP, Sonic & Knuckles lock-on, unknown header,
  invalid/oversize ROMs, mapper writes. Some atypical cartridges may
  require future explicit detection before they are safe to dump.
- Original `readWord()` uses the hardware-proven `MD_MODE_P10` HAL
  to read the standard header; ROM data uses the validated
  **read-only** `MD_MODE_ROM` kernel block API (2048-byte chunks).
  The adapter probes the identity a second time before streaming.
- The central CLI, **not the cartridge adapter**, owns NDJSON protocol,
  bytes-written progress, CRC32, output file publication, global bus
  locking, cancellation, error events and cleanup.
- `md.so` exports only `probe`, `read_rom` and `release`.
  It does not support SRAM/FRAM, EEPROM, flash, mapper writes,
  save restore, ROM writing or the complete upstream OSCR
  `getCartInfo()` / `readROM()` algorithms.

## Reproducible build and test

```sh
git submodule update --init third_party/oscr-firmware
make -f Makefile.migration test-native-md-module
make -f Makefile.migration stage-md-module
```

This compiles the genuine pinned OSCR C++ functions, the real generic
CLI, the metadata registry and test-only mock kernel fixture. It
compares the **actual dynamic `md.so`** over a fake kernel bus
byte-for-byte with the formerly hardware-proven standalone MD reader.
It also checks the disabled-module gate, valid probe metadata,
unsafe cartridge rejection, cancellation, no-clobber files,
NDJSON host progress and host-generated CRC32.

Staging output (not installed, not enabled):

```text
build/migration/stage/usr/lib/retrode3/cores-available/md.so
build/migration/stage/usr/lib/retrode3/cores-available/md.core
```

Only a controlled, trusted root install under
`/usr/lib/retrode3/cores-available/` and a symlink in
`/etc/retrode3/cores-enabled/` can activate it. Never overwrite an
existing deployed module without an upgrade/rollback plan.

## Accepted physical MegaDrive ROM dump on Retrode3 2.9.5 (2026-11-19)

**PASSED** for the first standard linear MegaDrive ROM. After building
and enabling the original-derived dynamic `md.so` on the real target,
the user read **Snake Rattle n Roll (Europe)** through the **common
`retrode3-cli` host** to
`/tmp/snake-rattle-n-roll-md-plugin.bin`. Final actual NDJSON:

```json
{"protocol":"retrode3-ndjson","version":1,"event":"result","request_id":"cli","ok":true,"system":"md","bytes_written":524288,"crc32":"543BED30","output":"/tmp/snake-rattle-n-roll-md-plugin.bin","verified":null}
```

The full 524288 bytes and CRC32 `543BED30` **exactly match** the
earlier independently verified real-cartridge standalone MD acceptance
reader. This hardware result validates the dynamic module, shared
NDJSON host, Linux read-only HAL and existing kernel MD ROM bulk path.
No fresh full probe JSON, independent `cmp` of the new output file or
special cartridge tests were submitted with this read. Automatic OSCR
database lookup is not yet connected to the shared host, so
`verified:null` is **expected**.

The original scope restrictions continue: standard direct-mapped
read-only ROMs up to 4 MiB only. No SRAM, 32X, SVP, lock-on, EEPROM,
mapper writes or save/flash operations. Physical success does not
mean the plugin is packaged for the release SD image or that web
enable/disable privileges are already installed.

## Reproducible MIPS hardware acceptance procedure (passed for first linear ROM)

1. Verify `test-native-md-module` and `stage-md-module` on the MIPS
   device using its GCC 4.9/C++11 and Python 3.4 toolchain.
2. Only after tests pass, explicitly install this stage-1 module with
   correct ownership/permissions, enable via `retrode3-corectl`,
   check `retrode3-cli --list-cores` reports `md` ready alongside
   the previously installed SNES core.
3. With known standard cartridge **Snake Rattle n Roll (Europe)**
   present and no legacy reader running, issue only:
   ```sh
   build/migration/retrode3-cli --protocol ndjson-v1 --core md --action probe
   ```
   Expected original physical standalone header: size `524288`,
   checksum `2152`, serial `GM MK-1541 -50`,
   mapping `linear`. Generic probe ABI currently reports size,
   title, checksum and mapping, not serial.
4. If expected, read to a fresh output path:
   ```sh
   build/migration/retrode3-cli --protocol ndjson-v1 --core md --action read-rom --output /tmp/snake-rattle-n-roll-md-plugin.bin
   ```
   Expected 524288 bytes, full-ROM CRC32 `543BED30`.
   If the earlier standalone reference remains, `cmp` the outputs.
5. Log actual physical results and chip/mapper limitations separately.
   **Do not claim physical acceptance before the new shared-host
   `md.so` passes these checks.** 

The global cartridge bus lock protects only the new host. Legacy SNES,
MD, NES test readers are not lock participants: never run them at the
same time. The shipping OS still needs boot-time lock-directory
creation and output-root policies before general deployment.

## Generic V3 MegaDrive adapter on develop (2026-11-20)

The MD shared module now exports the optional generic v3 callback table
alongside its original v1 operations. Its descriptor and manifest both use
version 0.2.0-v3, physical slot md. Original pinned Sanni code and the
physically accepted read-only kernel bus path are unchanged.

The md-linear-v1 capability schema advertises auto, layout and override.
The only safe mapping is linear. An explicit override may choose an even
ROM byte count from 512 to 4194304, never larger than the validated
cartridge header's declared size. The header-only bounded probe offers
a single md-linear layout and no game candidates: its displayed title and
checksum are not CRC-catalogue verification. Therefore it deliberately
reports identification_status unknown and allows automatic layout reading.
The result reports verification status not_checked, verified false; the
host still supplies the complete file CRC32.

The v3 adapter rejects any unsupported layout, candidate, banked mapping,
unknown override parameter, or attempt to use an override on a 32X, SVP,
lock-on or otherwise invalid header. No SRAM/save/flash writes or arbitrary
physical controls were added. Mock tests exercise the v3 selection and
automatic and override dumps. Full physical v3 regression, particularly
Snake Rattle n Roll 524288-byte ROM CRC32 543BED30, is still required
before master promotion.


## MegaDrive save discovery foundation (2026-11-20, develop)

**This does not enable save read or restore.** The existing read-only
512-byte ROM header probe now decodes the RA descriptor at
0x1B0..0x1BB into the generic `probe_result.save` field:
`detected`, `kind`, `start_address`, `end_address`,
`size_bytes`, `geometry_valid`, `read_supported:false`,
`write_supported:false`, and the reason for the hardware gate.
Cartridge header metadata alone is not hardware authorization.

Conservatively recognized logical formats:
- `F820`, odd-byte RAM from 0x200001
- `F820`, even-byte RAM from 0x200000
- `E020`, both-byte RAM from 0x200000
All first-stage geometry is bounded to 0x200000..0x20FFFF.
`F840` is parallel EEPROM and stays unsupported. Weird ranges,
check-sum-only cases and Sonic 3 FRAM require separate review. The new
pure, hardware-free pack/unpack helpers are tested for all three
standard data layouts by `test-md-save-layout` (C++11).

The pinned Sanni core and kernel are unchanged. No cartridge
`md_write`, SRAM enable, mapper write, FRAM /TIME pulse or VCC
manipulation has been added. The normal ROM dump still uses the
existing read-only path, and `retrode3-cli` does not expose
`read_save` or `write_save`.

**Kernel and host blockers to resolve before any live writes:**

1. The existing `retrode3-lib.c` `md_set_mapper(74161)` path uses
   an uninitialized `buf[0]` and cannot safely toggle SRAM.
2. The kernel's `MD_TIME` Sonic 3 FRAM handling documents
   potential data loss even during reads, due to RAM-CE and timing.
3. `md_set_voltage` contains `if (mV != 3300 || mV != 5000)`,
   which always rejects the requested voltage; do not rely on it.
4. The common v3 core ABI supports only ROM reads. A future
   versioned save ABI/host command needs explicit permissions,
   atomic, non-overwriting backups, validated restore image size,
   independent confirmation, and full read-back verification.

Suggested next gate: verify a known ordinary SRAM-equipped MegaDrive
cartridge and the exact mapper latch/electrical timing on a
non-valuable test cartridge. Implement read-save first; require two
matching backups before enabling any restoration path.

No assumption of hardware acceptance or production release should
be made from mocked header/codec tests.

## Unified ordinary SRAM read path (2026-11-30, develop)

The earlier discovery-only section is historical. The shared optional save ABI
now reads ordinary SRAM using the same generated upstream readPackedSram()
for all supported linear ROM sizes (512 B to 4 MiB), including overlapping
ROM/SRAM windows above 2 MiB. The sequence follows pinned OSCR enableSram(1),
readSram(), enableSram(0), with the host's two independent read passes.

Requires kernel develop at 43ff3e2401b5 or newer with MD_SRAM_LATCH mode 7.
Read mode 7 at byte address 0 returns software state; one Boolean byte written
at 0xa130f1 requests the reviewed TIME-only latch pulse (no CE/OE/WE).
The ordinary SRAM path never enters the special Sonic3 FRAM read mode. Mode 5
remains reserved for the CRC-approved Sonic3 path. Neither path uses legacy
MD_MODE_TIME or md_set_mapper. The status is software tracking, not proof
that a physical cartridge accepted the latch. A missing kernel ABI fails before
attempting a latch; failure/cancellation attempts disable, and removal invalidates
the per-open generation. Normal ROM block reads are unchanged when unlatched.

Only canonical validated SRAM geometry is supported; EEPROM, unsupported ROM
mappings and save restoration stay blocked. Mock fixtures exercise the same
sequence below, at and above 2 MiB (including 3/4 MiB overlap), packed byte lanes,
FRAM isolation and error cleanup. Electrical and physical cartridge acceptance
remain pending; compare actual save data with an independent known-good reader.

For overlapping ordinary SRAM, compare the pre-latch ROM bytes with the
post-latch packed save bytes using the generated reader. If all overlapping
bytes are identical, reject the backup rather than publishing a repeatable
ROM dump. This conservative check may reject a genuinely identical save.

## Ordinary SRAM restoration preparation (2026-11-30)

Cave Story MD (4 MiB) passed physical save readback on kernel 4dcc7696:
A130F1 with TIME and WE0 is necessary on that board. Sonic3 keeps TIME-only.
The generated packed writer now extracts the exact pinned OSCR writeSram()
loops and replaces only input storage and word I/O with checked callbacks.
The callback retains the upstream word address and lane type; packed input
size is checked before invoking it. Tests cover each lane, bounds, rejection
and cancellation. No live write callback or save-restore feature is enabled
by this generator change. The kernel write transport, durable backup,
cartridge identity and readback verification must precede exposure in the
normal CLI/Web flow. FRAM restore is excluded pending physical FRAM tests.

The shared CLI now accepts explicit NDJSON write_save with source and output
(the latter is the original backup). It requires ordinary SRAM and exact
packed source size, reads twice under the same bus lock and hardware scope,
publishes the backup without overwrite and syncs file and directory before
any write callback, then compares two complete readbacks with the source.
Kernel 109318cf or newer supplies bounded mode 8 (same-open latch required).
FRAM/EEPROM restore remains unsupported. Mock tests check every lane,
backup-before-write ordering, bad sizes, ignored latch and ignored/failed
write. Physical write acceptance is still pending.
