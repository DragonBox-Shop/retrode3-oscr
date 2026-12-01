# Retrode3 project status and next-step contract

> **Current handoff, 2026-12-01.** Read [AGENTS.md](../AGENTS.md),
> [the current hardware handoff](https://github.com/DragonBox-Shop/retrode3-kernel/blob/develop/docs/RETRODE3-HARDWARE-HANDOFF.md) and the relevant current source
> first. All sections dated November below are historical development logs,
> not authoritative current feature lists or release gates.

## 2026-12-01: Save retention and controller isolation (develop)

- Ordinary MD SRAM read/restore hardware-confirmed (Cave Story MD);
  restore progress added subsequently, confirmation still pending.
  Sonic 3 FRAM hardware test pending; no FRAM restore.
- Standard SNES SRAM read (modes 30/31, 2–128 KiB, chip type 2):
  Terranigma HiROM 8 KiB read works and original save retained when
  controller polling is inhibited (kernel 16bbbe00). Re-enabling polling
  in 52e71806 reproducibly lost the save again. No SNES restore yet.
  See [SNES development notes](snes-readonly.md).
- Kernel 99b08091 + OSCR c9d36a9b + OS fb5b8aa2 reserve quiet time
  across the whole CLI operation; hotplug serialization and uevent
  allocation fixes. All three must be deployed together. User confirmed
  session device exists and diagnostic parameter can be set; device
  still root:root 0600 at that point. Web permissions and physical
  acceptance pending. Default SNES polling remains inhibited until
  the explicit diagnostic test passes.
- Next: verify udev permissions, controller quiet reservation,
  SNES idle/transfer retention separately, MD/NES regressions and
  hotplug stability. Then remove the test switch and develop SNES restore
  from pinned Sanni source. No master promotion.

## 2026-11-20: MMC1 in the normal NES core and Web v2 (develop only)

**This section overrides the earlier historical SGROM-lab notes below.**
`retrode3-oscr/develop` now compiles 695 pinned Sanni MMC1 database
metadata records and the PRG/CHR mapper-1 ROM read implementation into
the **ordinary** `native-nes-module` `nes.so` (version
`0.2.0-nrom-mmc1`). No separate lab binary and no environment variable
are required. Read-only first/last 512-byte fingerprints provide NES
game/layout candidates; full CRC after dump confirms a unique title.
Supported geometries: 32–512 KiB PRG-ROM, 0–128 KiB CHR-ROM (supported
power-of-two sizes), mapper 1/submapper 0 or 5 (only 32 KiB PRG). The
32/32 and 128/32 KiB examples have native C++11/mock test coverage.

`retrode3/develop` Web v2 displays the CLI's cached
`candidates`/`read_layouts` from automatic read-only cartridge
insertion probing, provides a layout selector when ambiguous and
manual mapper/PRG/CHR/NT mirroring overrides when unknown, and
forwards that selection through the existing `POST /api/jobs`
and the common CLI's `read_rom`. The backend does not attempt
a ROM dump during insertion; it only schedules the existing 1024-byte
fingerprint probe. ROM files, CRC and cancellation remain owned by
the shared CLI. Web backend/JavaScript mock tests pass on develop.

**Battery-backed MMC1 carts are blocked** until NES_REG/M2/ROMSEL
write pulse timing is shown safe for PRG-RAM. The core additionally
rejects manual `battery=0` overrides when a pinned MMC1
fingerprint reveals battery-backed metadata. Unknown carts must be
tested with appropriate PCB knowledge; no safe SRAM-restore exists.
Mappers 2/3/4/7 retain their experimental write gates. Only
Rad Racer PAL 128/0 has prior real-device MMC1 CRC acceptance;
32/32 and 128/32 still need physical CRC validation.

Neither repository's `master` nor the actual Retrode3 installation
were updated by these source commits. The installed CLI, NES
`nes.so`, matching `nes.core` manifest, and Web v2 deployment
need coordinated upgrade/testing on the real device.
See [NES mapper status](NES-MAPPER-STATUS.md) and the
[OS Web v2 CLI integration document](https://github.com/DragonBox-Shop/retrode3/blob/develop/retrode3-web-control/v2/docs/cli-integration.md).

## Current authoritative state: three shared cores ready

- Stable `master` contains the shared CLI and physical SNES/MD/NES
  Stage-1 cores (one squash integration commit, `8b7d0f2`).
  Shared working branch is `develop`; changes are tested before
  another reviewed/squash promotion to `master`.
- Physical MIPS Retrode3 2.9.5 ROM CRC32s through the dynamic shared
  host: SNES Terranigma `6FB8A4DF` (4 MiB), MegaDrive
  Snake Rattle n Roll `543BED30` (524288 bytes), NES Excitebike
  `F749E780` (24592 bytes including iNES header).
- The developer device has exactly one installed CLI
  `/usr/bin/retrode3-cli`, toggler `/usr/sbin/retrode3-corectl`
  and root-owned `snes/md/nes` modules under
  `/usr/lib/retrode3/cores-available`; all list as ready.
  Previous `/usr/local/bin/oscr` and `retrode3-read/dump/info`
  programs were reported removed from that device. The *source*
  remains in Git for historical reference; do not reinstall legacy
  binaries.
- `retrode3-oscr/develop` adds the validated combined production
  staging target `make -f Makefile.migration test-release-stage`.
  This is not a released Debian package or flashable image.
- The **OS** repo (not this repo) now uses **SysV init** for
  `/run/lock/retrode3`, with tested init script
  `retrode3-core-runtime/etc/init.d/retrode3-core-runtime` and
  `root:www-data` lock at `0660`. The CLI creates/locks its
  `bus.lock` inode but not its parent. The incorrect systemd
  boot experiment was removed from OS master and develop, which were
  aligned again at `111f61a6`. Device reboot validation remains
  a separate check.
- Web v2 remains in OS branch `feature/web-control-v2`, not
  promoted. Existing backend default points to
  `/usr/local/bin/retrode3-cli` and installer can copy old binaries;
  new integration must use only `/usr/bin/retrode3-cli`, its
  dynamic plugin registry and limited `/usr/sbin/retrode3-corectl`.
  The web feature branch has diverged from OS `develop`, so
  reconcile it **without losing the SysV-init fix**.
- **NES Mapper 1 lab acceptance (2026-11-20):** Rad Racer PAL
  with manually confirmed SGROM/no-PRG-WRAM test setting produced
  131088 bytes (128 KiB PRG + 16-byte iNES header), PRG CRC32
  `654F4E90` matching the PAL reference and full-file CRC32
  `B78FDA39`. The temporary lab `nes.so` was restored afterward.
  This does **not** authorize Mapper 1 in production, other MMC1
  boards, PRG-WRAM writes, or automated Web activation.
  See [NES mapper handoff](NES-MAPPER-STATUS.md) and
  [MMC1 lab acceptance](nes-mmc1-sgrom-lab.md).
- **NES Mapper 1 DB/CHR lab expansion (2026-11-20, develop-only):**
  The new `native-nes-mmc1-lab` now supports PRG-ROM
  32/64/128/256/512 KiB and CHR-ROM 0/8/16/32/64/128 KiB
  (CHR=0 means CHR-RAM). All 695 pinned Sanni MMC1 metadata
  records are compiled in; the 1024-byte fast probe never
  performs register writes, and post-dump payload CRC can verify
  game titles. `tools/nes-mmc1-lab.sh` supports auto-detection
  or explicit manual PRG/CHR layouts, only with no-battery test
  acknowledgement; the existing NES core is restored afterward.
  The **32+32 KiB and 128+32 KiB test cartridges remain physically
  unverified** pending new user CRCs. Battery-backed FF1/FF2 must
  wait for tested SRAM backup/restore and kernel timing.
  See [MMC1 full lab](nes-mmc1-general-lab.md).
- **Immediate work:** finish tested Web v2 path/privilege and
  cartridge-presence handling in OS `develop`, verify against
  real Retrode3 and only then squash-merge to OS `master`.
  Packaging, kernel pinning and SD-image automation follow separately.
  No special mapper/save/flash writes are approved.

---

## Historical development log (superseded when conflicting with snapshot)

# Retrode3 project status and next-step contract

Updated: 2026-11-19
Main development line: master (subject to integration CI); OS/web deployment is separate.
Purpose: durable, source-controlled project memory for contributors and assistants.
Read [AGENTS.md](../AGENTS.md) and the
[OSCR migration architecture](oscr-firmware-migration.md) before editing.

## Project goal

Retain our own Retrode3 Linux CLI and web UI. Compile original Sanni OSCR
cartridge-core algorithms as separately linkable libraries, including the
original mapper and special-chip logic where hardware supports it. Use a
common Retrode3 HAL backed by the kernel slot drivers. Our own cartridges,
Retrode2-style adapter/plugin support and other extensions should use the
same core interface. Do not duplicate mapper algorithms already maintained
upstream. Keep `third_party/oscr-firmware` pinned and untouched; contribute
general fixes and useful HAL abstractions upstream after review.

Related repositories:
- `DragonBox-Shop/retrode3-oscr` (this repository; active migration here)
- `DragonBox-Shop/retrode3-kernel` (GPIO, slot devices, timing)
- `DragonBox-Shop/retrode3` (Debian-based OS/web frontend)
- `DragonBox-Shop/retrode3-hardware` (boards and adapters)
- `oscartreader/oscr-firmware` (original new OSCR upstream)

## Hardware verification: observed, not inferred

- **Native C++ MegaDrive stage-1 linear read-only path verified on Retrode3
  2.9.5** with Snake Rattle n Roll (Europe). The upstream-derived
  `readWord()` probe returned 524288 bytes by header, checksum `2152`,
  serial `GM MK-1541 -50`, region `E`, mapping `linear`.
  Two physical native partial-CLI dumps each wrote exactly 524288 bytes and
  `cmp` confirmed they were byte-identical. Full-ROM CRC32 `543BED30`
  matches the separate pinned original
  [OSCR MD database](https://github.com/oscartreader/oscr-databases/blob/87a48948c6a04260205f148d313614cc44e05cd5/data/md.json)
  entry `Snake Rattle n Roll (Europe)`. SHA256 of the first dump:
  `26643484b639a10e0f889940a1556acbd8f9bcddb6de5b5a0ff2167104605200`.
  The CLI still reports `verified:null` because native database matching
  is **not yet implemented**. The full upstream `getCartInfo()` and
  `readROM()` have **not** been ported.
- The MegaDrive hardware testing previously exposed a genuine GPIO/OE
  settle-time problem in the kernel driver. The kernel was patched to delay
  sampling after asserting OE. Avoid ignoring hardware timing while porting
  mapper and special-chip control.
- Python read-only SNES LoROM: Super Turrican (Europe), 524288 bytes,
  OSCR CRC32 `D0A1BF12`. Two physical dumps were compared byte-for-byte
  and were identical.
- Python read-only SNES HiROM: Terranigma (Germany) (Rev 1), 4194304 bytes,
  OSCR CRC32 `6FB8A4DF`. Physical dump verified by OSCR CRC32.
- **Native C++ OSCR test runner compiled on actual Retrode3 2.9.5 hardware**
  after installing the C++ compiler and fixing a C `case` declaration in
  `retrode3-lib.c`.
- **Original upstream C++ `checkcart()` verified on real hardware** with
  Terranigma: `hi`, 4194304 bytes, chip type 2, checksum `3856`,
  title `TERRANIGMA D`.
- **Original upstream C++ `readHiRomBanks()` verified on real hardware**:
  `/tmp/terranigma-oscr-cpp.sfc` compared byte-for-byte equal to the
  Python reference `/tmp/terranigma-germany-rev1.sfc`; full CRC32
  `6FB8A4DF`.
- Physical native C++ LoROM readback comparison is **not yet reported**.
- Measured 4 MiB Terranigma HiROM on real Retrode3: original OSCR C++
  **164.49s** real / 0.00s user / 31.32s sys, Python **170.68s** real /
  2.84s user / 31.75s sys. C++ was ~3.6% faster in these single runs;
  both share the kernel bus and larger hardware timing optimizations remain.

## Native MegaDrive stage 1 (feature branch; CI and standard linear ROM hardware verification passed)

The isolated `feature/native-md-stage1` branch adds a generated static
`liboscr-md-core.a` from the pinned original `MegaDrive.cpp` methods
`readWord()` (AVR bus boundary replaced with the existing typed Linux HAL)
and `copyToRomName()` (unchanged). The source generator hard-fails on
unexpected changes to the upstream methods. The submodule is not edited.

`oscr-md-native` currently supports a read-only standard SEGA-header probe
through the upstream-derived `readWord()` and linear ROM dumping using the
already tested kernel `MD_MODE_ROM` bulk-read interface. It reports CRC32
and publishes files without overwrite. Explicitly excluded: 32X, SVP,
Sonic & Knuckles lock-on, ROMs above 4 MiB, mapper writes, RAM, EEPROM,
flash and special modes. This is **not** the original complete MD
`getCartInfo()` or `readROM()`; those require a separate guarded HAL port.
Automatic size and name in this partial stage come from the raw standard MD
header and one upstream naming helper, not the full upstream title/size
corrections, mapping or database logic.

Build and mock tests: `make -f Makefile.migration test-native-md` and
`make -f Makefile.migration native-md` after submodule init. The dedicated
CI workflow is `.github/workflows/native-md-migration.yml`. Dedicated workflow [run 44216393549](https://github.com/DragonBox-Shop/retrode3-oscr/actions/runs/44216393549)
**passed** including native C++ mock tests and Linux link against the C slot
library. Native `readWord()` physical header probe and two bit-identical
512-KiB dumps of Snake Rattle n Roll (Europe) have passed on real hardware;
full CRC32 `543BED30` matches the pinned original OSCR MD database entry.
Native CLI database lookup and the complete upstream MegaDrive reader
remain pending. Reproduce with [MD stage-1 hardware instructions](oscr-linux-md-stage1.md). Never
start by testing a write-dependent special cart.

## Shared native host architecture (decision 2026-11-18)

**All console cores share one Retrode3-owned CLI and NDJSON v1 runtime.**
Progress updates, cancellation, checksums, safe/atomic files, request IDs,
protocol error reporting, per-slot job exclusivity, command validation and
capability discovery belong exclusively to this common host, **not** to
individual Sanni cartridge cores. Never reimplement these separately in
NES, MegaDrive, SNES or add them to the upstream checkout. The original
Sanni ROM/save/mapper algorithms should remain pristine except for small,
deterministic GPIO-to-typed-HAL substitutions. POSIX/OSCR Storage,
ProgressBar, UI, Power and Time shims call shared host services.

The two native per-console binaries currently in this repository are
**acceptance prototypes**. `oscr-snes-native` already implements NDJSON
v1 and is physically verified; `oscr-md-native` is a one-shot JSON
acceptance runner only. Neither is the target production architecture.
Extract/reuse the existing `ndjson_protocol` parser in a single common
Retrode3 executable, then register each static core library using a typed
`probe / read_rom / read_save / capabilities` interface and host callbacks
for progress/cancel/output. Core capabilities must distinguish implemented
features from upstream-declared and physically-verified features; never
advertise unsupported mapper/save writes. The web frontend/backend is being
developed separately in the Retrode3 OS project and should not require
per-core process/protocol special cases.

**Next implementation sequence:** first establish the common host/core API
and move the proven SNES/MD runtime wrappers to it without changing the
working hardware paths; then add the original MD metadata/mapper/save
algorithms behind that adapter. NES follows MD. Keep CI tests and real-cart
read-only checks at each step. No claim that this runtime is implemented
until code and tests demonstrate it.

## Offline-preinstalled core registry (feature branch; CI passed, MIPS acceptance pending)

The SD-card image is intended to include **all released, hardware-safe
cores** and dependencies offline. Runtime enablement is separate from
installation: package-installed `<id>.so` and static `<id>.core` manifests
live in `/usr/lib/retrode3/cores-available`; root-managed, exact-target
symlinks under `/etc/retrode3/cores-enabled` determine which modules
may be loaded. This follows Apache's sites-available/sites-enabled model.
An installed but disabled module remains discoverable in the CLI output,
with `enabled:false` and `status:"disabled"`, and is **never dlopened**.
The root-only `retrode3-corectl enable|disable <id>` manipulates only these
links. The UI's privileged backend bridge is not implemented in this repo.

The development branch `feature/core-registry` now has a C++11 discovery
CLI, a versioned descriptor ABI, manifest parsing, strict symlink target
checks, a privileged fixed-path activation helper, and synthetic
mock-install/enable/disable tests. All discovered
modules remain `usable:false` with no actions until a safe operation ABI
and genuine OSCR `.so` adapters exist. The actual production Cores and
image packaging **do not yet exist**. The
[core-registry CI run 44221703495](https://github.com/DragonBox-Shop/retrode3-oscr/actions/runs/44221703495)
**passed** (build, simulated enable/disable, manifest checks and invalid
symlink rejection); target Retrode3 MIPS execution is still pending. This implementation does not touch the pinned
upstream OSCR source or the physically verified SNES/MD acceptance binaries.
See [core registry contract](core-registry.md).

## Actual Retrode3 2.9.5 native MIPS build and Python 3.4 test fix (2026-11-18)

Real target-device output confirms `make -f Makefile.migration
stage-snes-module` **succeeded** using the device's C++11 compiler: compiled
`retrode3-lib.c` and the pinned upstream-derived generated SNES C++ as
PIC, linked `build/migration/snes.so`, and staged both `snes.so` and
`snes.core` into the non-live image directory. The production common
`retrode3-cli --list-cores` returned the correct empty `cores:[]` because
no core was installed/enabled on the actual filesystem.

The first `test-native-snes-module` run on the MIPS device stopped in its
legacy `test_native_snes.py` prerequisite: 8/16 test methods raised
`AttributeError` because `pathlib.Path.read_bytes()`,
`Path.write_bytes()` and `Path.read_text()` are Python >=3.5 APIs but
the device runs Python 3.4. The other 8 methods passed. This was a **test
harness compatibility error**, not a core C++ compile/read failure. On
`feature/shared-core-host`, all SNES test file reads/writes now use
`io.open(str(path), ...)` and a separate static compatibility regression
test `test_python34_compat.py` runs before native SNES acceptance tests.
A complete MIPS `test-native-snes-module` retest and **physical** SNES
ROM/CRC validation are still pending. Do not claim hardware verification
of the new shared-host `.so` based on the successful build alone.

## Target GCC 4.9 ABI initializer fix (2026-11-18)

A second native Retrode3 2.9.5 acceptance run confirmed **all 16**
legacy native SNES tests pass on Python 3.4 after the `io.open()` fix.
The next `native-core-registry` build then failed in
`src/retrode3/retrode3_cli.cpp`: GCC 4.9 with
`-Werror=missing-field-initializers` rejects
`retrode3_probe_v1 result = {};`. The host now explicitly zeroes this
POD C-ABI structure with `std::memset(&result, 0, sizeof(result))` before
setting `struct_size`. The compiler warning is **not disabled**.
**Retested successfully on the physical Retrode3 2.9.5 (MIPS, GCC 4.9,
Python 3.4): `make -f Makefile.migration test-native-snes-module` passed
all 41 tests:** 1 Python 3.4 compatibility guard, 16 original SNES native
reader tests, 11 offline registry/enablement tests, 9 shared host
NDJSON/CRC/cancel/locking tests, and 4 actual upstream-derived SNES dynamic
adapter tests with the mock bus. The real dynamic `.so` also builds/stages.
This validates the toolchain and virtual kernel adapter on target, **not yet
a physical ROM dump through the new shared CLI**. Next: controlled manual
installation of `snes.so`, read-only probe of known Terranigma HiROM
(4194304 bytes, expected checksum 3856), then a fresh no-overwrite ROM
dump checked against previously verified CRC32 `6FB8A4DF`.

## Complete shared-host SNES ROM dump physically verified (2026-11-19)

**First complete, real-cartridge end-to-end proof for the new shared host /
dynamically loaded Sanni-derived SNES core.** The user read Terranigma
(Germany) Rev 1 through the installed, enabled `snes.so` with
`build/migration/retrode3-cli --protocol ndjson-v1 --core snes
--action read-rom --output /tmp/terranigma-plugin.sfc`.
During the hardware read the **shared CLI**, not the core, emitted
progress over NDJSON. The final event from actual Retrode3 hardware was:

```json
{"protocol":"retrode3-ndjson","version":1,"event":"result","request_id":"cli","ok":true,"system":"snes","bytes_written":4194304,"crc32":"6FB8A4DF","output":"/tmp/terranigma-plugin.sfc","verified":null}
```

The 4194304-byte output and CRC32 **match** the previously verified
Terranigma reference `6FB8A4DF`. This validates the entire real physical
standard HiROM ROM-reading chain: shared CLI/progress/file/CRC, dynamic
core ABI, generated original OSCR bank routine, POSIX/HAL and kernel bus.
`verified:null` still correctly indicates that the **automatic OSCR
database lookup** is not integrated; the CRC was compared manually.
No independent `cmp` with the reference file was reported for this new
output, and no physical LoROM read through the new shared module was
reported yet.

**Scope limitation remains unchanged:** this is stage-1 standard SNES
LoROM/HiROM up to 4 MiB. Full original Sanni `readROM()`,
special/enhancement-chip dispatch (e.g. SuperFX, SA-1, CX4, S-DD1,
SPC7110), cartridge SRAM backup/restore and save-writing functions
are **not implemented or enabled** in the dynamic plugin. The core must
not advertise those capabilities. Next priority is hardening/packaging
the common host and converting the existing verified MD stage-1 reader
to the same ABI; expanded SNES special-chip/SRAM operations follow via
reviewed typed HAL and physical save-safety tests.

## Actual MIPS dynamic SNES physical probe accepted (2026-11-19)

Using the installed, enabled `snes.so` via the **single new shared
host**, the user ran:

```sh
build/migration/retrode3-cli --protocol ndjson-v1 --core snes --action probe
```

The live Retrode3 2.9.5 physical Terranigma cartridge produced:

```json
{"protocol":"retrode3-ndjson","version":1,"event":"probe_result","request_id":"cli","system":"snes","mapping":"hi","size_bytes":4194304,"title":"TERRANIGMA D","checksum":"3856","candidates":[],"candidate_lookup":"not_integrated"}
```

All fields match the previously verified cartridge; this validates
physical hardware probe through the common host, dynamically loaded OSCR
SNES adapter, shared POSIX HAL and Linux kernel. **Full ROM dumping and
CRC32 through this new shared-host pathway remain untested** at this point.
Next test is read-only `--action read-rom --output
/tmp/terranigma-plugin.sfc`, compare result CRC32 to previously established
`6FB8A4DF`, and (if reference exists) compare files byte-for-byte.
Do not enable SRAM, special chips or save restore yet.

## Actual MIPS dynamic core registration accepted (2026-11-19)

On real Retrode3 2.9.5 hardware, following 41/41 C++11/Python 3.4
host-and-mock tests, the user copied the generated pinned-upstream-derived
`snes.so` and `packaging/cores/snes.core` into
`/usr/lib/retrode3/cores-available/`, ran
`build/migration/retrode3-corectl enable snes` successfully, and
`build/migration/retrode3-cli --list-cores` emitted:

```json
{"id":"snes","name":"Super Nintendo","version":"0.1.0-stage1","slot":"snes","installed":true,"enabled":true,"status":"ready","usable":true,"actions":["probe","read_rom"]}
```

Thus real target-side module loading, descriptor and operation ABI matching,
and offline enablement are confirmed. **No physical cartridge probe or ROM
read via the shared host has yet been reported.** Next safe step: read-only
`--protocol ndjson-v1 --core snes --action probe` with known Terranigma
(Germany) Rev 1 inserted, confirm HiROM, 4194304 bytes, checksum `3856`.
Do not run the legacy acceptance reader concurrently because it does not
participate in the shared bus lock. If probe succeeds, read a fresh ROM file
and confirm full CRC32 `6FB8A4DF` against the previously proven reference.
Special chips and saves remain outside stage-1 capability.

## MegaDrive shared-host dynamic core physical ROM acceptance PASSED (2026-11-19)

**Confirmed by output from the real Retrode3 2.9.5 target:** after the
user compiled, installed and enabled the new original-OSCR-derived
`md.so` from `feature/shared-md-core`, the central shared
`retrode3-cli` ran a complete read-only ROM dump of
**Snake Rattle n Roll (Europe)** through the genuine MegaDrive module.

```json
{"protocol":"retrode3-ndjson","version":1,"event":"result","request_id":"cli","ok":true,"system":"md","bytes_written":524288,"crc32":"543BED30","output":"/tmp/snake-rattle-n-roll-md-plugin.bin","verified":null}
```

The complete ROM's **524288-byte size and CRC32 `543BED30` match
the independently verified earlier standalone OSCR-derived MegaDrive
hardware reader**. This confirms the common NDJSON host, real dynamic
MegaDrive core ABI, HAL/kernel and ROM data path work together on
physical hardware. Note that `verified:null` is expected: the
generic host's automatic full-ROM database verification is not yet
integrated; the CRC comparison was made against the prior known-good
reference. An independent `cmp` of this newest file against the
archived file was not reported, and detailed fresh probe JSON was not
supplied.

**Physical shared-host acceptance status:**
- **SNES HiROM** Terranigma D: 4194304 bytes, CRC32 `6FB8A4DF`.
- **MegaDrive linear ROM** Snake Rattle n Roll: 524288 bytes, CRC32
  `543BED30`.
- NES NROM remains CI/mock proven only, physical target acceptance
  pending on separate `feature/shared-nes-core` draft PR #7.

Stage-1 MD still deliberately excludes 32X, SVP, lock-on, mappers,
ROMs over 4 MiB, SRAM/FRAM, EEPROM, flash and save writes. The core
is physically accepted only for the tested standard linear read path.
Image packaging, safe web enable/disable privilege bridge and release
hardening remain separate work.

## MegaDrive dynamic adapter implemented, CI/mock passed (2026-11-19)

Working branch: **`feature/shared-md-core`**, stacked draft
[PR #6](https://github.com/DragonBox-Shop/retrode3-oscr/pull/6) on
the already physically verified common SNES runtime PR #5.

The original Sanni-derived native MegaDrive stage-1 ROM reader
(`MegaDrive::readWord()` plus `copyToRomName()` from the pinned
`MegaDrive.cpp`) now exposes a real independently loadable
`build/migration/md.so` with `md.core` metadata. The validated
read-only header probe was factored into
`oscr_md_stage1.cpp` and is shared by the legacy acceptance CLI and
the new dynamic module; original extracted OSCR remains intact.
The existing kernel HAL still uses `MD_MODE_P10` for header and
`MD_MODE_ROM` for bulk ROM reads. The module uses the standard
`probe/read_rom/release` ABI, streams bytes through common-host
callbacks, and has **no per-plugin NDJSON, CRC, progress, output file,
or cancel dispatch**. The shared host owns those.

Normal 512 B..4 MiB direct-mapped MegaDrive ROMs only, **no**
32X/SVP/Sonic & Knuckles lock-on/mapper writes/flash/SRAM/FRAM/EEPROM.
Unrecognized and incompatible headers fail closed. Module-probe identity
is checked again before ROM streaming. No new kernel write operations.

**Dedicated MegaDrive CI passed:** generated upstream source guard,
legacy native mock regression (7 tests), real generated `md.so`
mock-host integration (7 new tests) including byte-for-byte output
comparison against the legacy reader, plus existing registry (11 tests)
and common host (9 tests). Offline `stage-md-module` compiled a
release `.so` and staged a `md.core` descriptor without installation.
The independent core-registry workflow also includes MD test/staging.
All new tests are Python 3.4 compatible and compile as C++11.

**Not yet hardware verified for new `md.so`:** run on actual MIPS
Retrode3 2.9.5 with GCC 4.9 and Python 3.4, then explicitly install
and enable module only after passing tests. Read standard
Snake Rattle n Roll (Europe) cartridge to a new file through the
**shared CLI** and compare final 524288 bytes / CRC32 `543BED30`
to the previously verified *legacy* physical reference. Other special
mappers/SRAM remain future work. See
[shared-md-core.md](shared-md-core.md) for safe reproduction.

## NES NROM live physical full-ROM acceptance: PASSED (2026-11-19)

**Hardware-verified on real Retrode3 2.9.5 MIPS:** Compiled,
installed and enabled the original-Sanni-bank-loop-derived `nes.so`.
The real generic CLI `--list-cores` reported **md, nes and snes**
all `ready`, `usable:true`, offering `["probe","read_rom"]`.

**Physical read-only Excitebike (Europe) probe** on the NES slot:

```json
{"protocol":"retrode3-ndjson","version":1,"event":"probe_result","request_id":"cli","system":"nes","mapping":"nrom","size_bytes":24592,"title":"Excitebike (Europe)","checksum":"8A0C7337","candidates":[],"candidate_lookup":"not_integrated"}
```

The user then performed an actual **complete ROM dump** through
the same common CLI:

```sh
build/migration/retrode3-cli --protocol ndjson-v1 --core nes --action read-rom --output /tmp/excitebike-nes-plugin.nes
```

The shared CLI (not the NES core) emitted real bytes-written progress
at 0, 4112, 8208, 12304, 16400, 20496 and 24592 bytes,
ending at exactly 100%. Final physical NDJSON:

```json
{"protocol":"retrode3-ndjson","version":1,"event":"result","request_id":"cli","ok":true,"system":"nes","bytes_written":24592,"crc32":"F749E780","output":"/tmp/excitebike-nes-plugin.nes","verified":null}
```

**Full-file CRC independently cross-checked algebraically:** the exact
original OSCR DB iNES header `4E45531A010101080000000001000020`
(16 bytes; header CRC32 `43EABD6C`) concatenated with 24576 bytes of
PRG+CHR data whose catalog-verified payload CRC32 is `8A0C7337`
must yield the entire-file CRC32 **`F749E780`** by `zlib.crc32_combine`.
This exactly matches the physically read file, validating the complete
NROM ROM data path, correct 16-byte header, PRG/CHR output order,
shared host CRC, progress and file publication. A separate new-file
byte-for-byte `cmp` against an archived independent reference has not
been reported; this is a CRC-matched hardware acceptance.

**Three console types now complete real full-ROM reads through the
same common NDJSON host:**
- SNES HiROM Terranigma D: **4194304** bytes, CRC32 `6FB8A4DF`.
- MegaDrive linear Snake Rattle n Roll: **524288** bytes,
  CRC32 `543BED30`.
- NES NROM Excitebike Europe: **24592** bytes, full .nes CRC32
  `F749E780`, PRG+CHR CRC32 `8A0C7337`.

The host fields `candidate_lookup:"not_integrated"` and
`verified:null` remain correct for the **generic host-wide** OSCR
database lookup, which is separate from the **working pinned internal
NES NROM catalog**. This is **stage-1 mapper 0 only**, not hardware
acceptance of arbitrary NES mapper/cart, save RAM or mapper writes.
Release packaging and web privilege integration remain pending.

## NES NROM dynamic adapter, first CI/mock acceptance (2026-11-19)

Working branch **`feature/shared-nes-core`**, stacked draft
[PR #7](https://github.com/DragonBox-Shop/retrode3-oscr/pull/7)
on shared-host PR #5. It is **independent of the parallel
`feature/shared-md-core` PR #6**, so ongoing MD hardware tests are
not disturbed.

A genuine stage-1 dynamic `build/migration/nes.so` now exports the
common `probe/read_rom/release` C ABI, sharing host NDJSON,
real bytes-written progress, CRC32, cancel, global bus lock and
no-clobber output. Its generated OSCR C++ retains **Sanni's original
`NES::dumpBankPRG` and `NES::dumpBankCHR` bank-order loops** from
pinned `NES.cpp`; original per-byte AVR dump readers were explicitly
substituted by batched 512-byte Linux `nes_read()` HAL calls, protected
by a strict source-change guard. The upstream submodule is unchanged.

NES has no physical ROM header, so the core uses Sanni's original
first/last 512-byte CPU PRG CRC32 candidate lookup plus a complete
PRG+CHR CRC check to identify exactly **one** original NES mapper-0
database record. A compact pinned NROM catalog contains **226** records
derived from `oscartreader/oscr-databases` commit
`87a48948c6a04260205f148d313614cc44e05cd5`. Only NROM mapper 0,
submapper 0, 16/32 KiB PRG, 0/8 KiB CHR without trainer; unknown/
ambiguous carts fail closed. No mapper writes, SRAM, EEPROM, save
restore or arbitrary user-selectable geometry. Read output is the
exact 16-byte verified catalog iNES/NES2 header followed by original
Sanni PRG/CHR bank ordering. **Probe's `checksum` is CRC32 of raw
PRG+CHR, while host `result.crc32` covers the final .nes file
including the 16-byte header.**

Dedicated native NES CI **passed all 10 module tests** using a
genuine original-Sanni-derived `.so` against a mocked Linux NES kernel:
original-source guard, NROM-128/NROM-256 (16/32 KiB PRG with 0/8 KiB CHR),
full `.nes` byte comparisons, fingerprint and payload CRC identification,
bad/empty cart refusal, cancellation, no-overwrite and offline staging.
The extra cross-core test registers both NES and SNES through the SAME
central host. Separate general CI, MegaDrive legacy CI, native NES CI,
and shared core-registry CI all passed at tested commit
`721487bcd1b86fc1997db15f2af845768042f16c`.
The four separately labeled NROM mock cartridges use distinct PRG
fingerprints: deliberately using identical PRG data with and without
CHR created a real ambiguity, which the fail-closed check correctly
rejected and we preserved.
Python 3.4 compatibility is checked by the existing static test guard.
See [shared-nes-core.md](shared-nes-core.md).

**Not physically verified yet.** Hardware acceptance requires first
MIPS GCC 4.9 build and test on actual Retrode3 2.9.5, then known
real NROM Excitebike (Europe) read-only probe (catalog PRG+CHR CRC
`8A0C7337`, output size 24592 bytes), then complete new .nes dump
and comparison to prior reference if available. Do not interrupt the
ongoing MegaDrive hardware test by switching its checkout.
NES additional mappers require separately reviewed safe kernel/HAL
control, and the initial database-only fingerprint gate will not
support unknown/homebrew NROM until an explicit safe selection API
is added to the shared host.

## Prioritized next-core roadmap and Retrode adapters (2026-11-19)

User-confirmed strategy: **finish the common architecture first**, then port
the existing **MegaDrive** and **NES** readers into the shared module ABI,
before adding Retrode physical plugins. Preferred order:

1. **MegaDrive first:** already physically hardware-verified as a standalone
   original-OSCR-derived C++ stage-1 standard linear ROM reader; wrap the
   existing code in a dynamic `md.so` adapter with host-owned NDJSON,
   progress, CRC, cancellation and no-clobber output. Test physical CRC
   `543BED30` against Snake Rattle n Roll (Europe). Do not claim
   mapper/save/full original OSCR coverage.
2. **NES second:** adapt original Sanni mapper/PRG/CHR algorithms into the
   common ABI, starting with verified mapper-0 read-only operation. Expand
   mapper capabilities only as kernel/HAL transactions permit.
3. **Retrode SMS adapter third:** physical original Retrode Master System
   plugin is now available for tests. Important upstream discovery:
   pinned `oscartreader/oscr-firmware/src/cores/SMS.cpp` **already has**
   explicit `SMSMode::SMSRetrode` and `SMSMode::GGRetrode` paths,
   bank-switched ROM reading plus SRAM read/write algorithms. Reuse
   that original source rather than creating a duplicate Master System
   ROM algorithm. The hardware transaction HAL still needs review:
   reads and **controlled** writes to SMS mapper addresses
   `0xFFFC`-`0xFFFF`, correct Retrode adapter pin and data-lane mapping,
   voltage, direction and timing. No uncontrolled save writes.
4. **Retrode GB/GBA and N64 adapters:** original pinned upstream includes
   `GameBoy.cpp`, `GameBoyAdvance.cpp`, `N64.cpp`; assess adapter
   pinouts, physical slot compatibility, voltage and electrical control
   on Retrode3. Reuse upstream algorithms behind adapters, not duplicate
   per-console CLI code. Physical plug-ins are available for testing.
5. Optional upstream work: propose small generic reusable Linux HAL or
   Retrode-adapter support improvements to Sanni after reviewing electrical
   compatibility and validating on an actual Sanni CartReader. The original
   upstream SMS already recognizes Retrode SMS adapters; do not imply
   initial upstream support needs to be invented. Do not push upstream
   without explicit owner authorization.

Real full shared-host SNES HiROM dump (Terranigma 4 MiB, CRC32 `6FB8A4DF`)
is already physically successful; advanced SNES chips/SRAM remain future
capability-gated tasks. Prioritize shared CLI, safe packaging and adapter
contracts before breadth of consoles.

## Shared operation runtime and first real dynamic core (2026-11-18)

Branch `feature/shared-core-host` (draft PR #5, parent
`feature/core-registry`) now implements a **single** operational NDJSON
host accepting per-core `list_cores`, `get_capabilities`, `probe`,
`read_rom` and `cancel` commands, plus generic one-shot NDJSON
`--core ID --action probe|read-rom` commands. The separate versioned C operation ABI
passes safe probe metadata and byte streams to the host; the host owns file
output, checksum, progress, cancellation, and no-overwrite publication.
Disabled cores and descriptor-only modules cannot execute cartridge jobs.
A nonblocking `flock` on `/run/lock/retrode3/bus.lock` protects the new
common host across processes, but the older acceptance executables **do not
participate** and must not run concurrently on the shared bus. The OS image
still needs to create the lock directory with appropriate permissions.

Crucially, `make -f Makefile.migration native-snes-module` now builds a
**real generated upstream-derived SNES `snes.so`** (LoROM/HiROM,
up to 4 MiB, no enhanced chips or SRAM), not merely a synthetic fixture.
`src/retrode3/oscr_snes_posix.cpp` is shared by the existing acceptance
binary and this dynamic adapter. Its output bytes now flow through the
common host callbacks; tests compare them against the old native runner
using the same synthetic kernel bus. The build also stages the module and
manifest offline (no live system installation). **This new module remains
MIPS hardware-test pending**, and is not a shipping replacement yet.

Dedicated CI includes common-host mocked ROM/progress/CRC and cancellation,
core enable/disable and invalid path tests, genuine original SNES dynamic
module byte-for-byte comparison against the established acceptance path,
plus legacy SNES/MD regressions. Document any final workflow run and physical
acceptance separately. See [shared host instructions](shared-core-host.md).
The complete Sanni special-chip/SRAM/Mapper modules, production packages,
web backend service and per-core capability/EEPROM operations remain future
steps; do not enable them prematurely.

## MegaDrive next-stage scope: all feasible special carts and saves (2026-11-18)

The goal is broader than standard linear ROMs: integrate the **original**
Sanni `MegaDrive.cpp` cartridge algorithms and mapper handlers where the
Retrode3 kernel and electrical hardware actually support their bus semantics.
Do not claim universal compatibility without individual cartridge evidence.
The current partial native library does not yet include these functions.

Pinned upstream integrates saves **inside the MegaDrive core**: `getCartInfo()`
identifies SRAM arrangements (low/odd, high/even, both byte lanes), serial
EEPROM and various special cases; `readSram()`, `readEEP()`, and the
Sega-CD backup RAM cartridge `readBram()` are separate *actions* within
MegaDrive, not independent console cores. `writeSram()`, `writeEEP()`,
`writeBram()` and flash programming also exist upstream but must remain
unavailable until an explicit, separately reviewed restore/write stage.

Planned incremental integration:
1. Separate pure metadata/header recognition from `getCartInfo()` side
   effects. Its upstream implementation invokes cartridge power transitions
   and, for Sonic & Knuckles plus Sonic 2, `writeSSF2Map()`; do not run this
   unguarded for a generic probe.
2. Port the remaining upstream ROM and mapper logic using small strictly
   verified source overlays and **typed kernel-level bus transactions**:
   banked SSF2 / expanded ROMs, lock-on, Realtec, 32X and SVP as electrically
   feasible. Keep tested linear reads as a regression reference. Each mode
   needs a separate mock and physical CRC/byte comparison.
3. Implement **save backup only**, with detected low/high/both SRAM wiring,
   EEPROM protocols, Sonic 3 FRAM and Sega-CD backup RAM as separately
   capability-gated operations. An SRAM/FRAM *read* can still require a
   mapper/control-register **write** to expose memory; this must be explicit,
   reviewed for timing and save integrity. `retrode3-lib.h` warns that the
   generic `MD_MODE_TIME` path for Sonic 3 FRAM is glitchy and even reads
   can lose data; use the dedicated `MD_MODE_ENSRAM` / `md_enablefram()`
   design only after confirming the cart identity and kernel behavior.
4. Save restore, flash/erase, unknown hardware and risky mapper probing
   remain disabled until separate electrical review, backups and approval.

All systems should eventually expose these actions via the same capability
registry and NDJSON model. **Do not equate read-only user intention with
zero electrical writes**, and do not probe arbitrary unknown mappers by
writing control registers.

## Current implementation and limitations

`make -f Makefile.migration native-snes` now builds:
- `build/migration/liboscr-snes-core.a`, an independent static archive
  generated reproducibly from the pinned original OSCR C++ `checkcart()`,
  `readLoRomBanks()`, and `readHiRomBanks()` methods;
- `build/migration/oscr-snes-native`, our own Linux read-only CLI linked
  against that archive, plus `retrode3-lib.c`.

The generator `tools/build-linux-snes-core.py` has a Python 3.4-compatible
source reading/writing path. The native partial stage uses C++11 on old
Debian/Letux MIPS. CI has mocked LoROM/HiROM tests and an actual Linux
compile. Upstream C++ files are never modified inside the submodule.

**Not implemented:** native OSCR CRDB lookup and alternate sizes, most
special-chip and mapper paths, save RAM, NES/MD native OSCR cores, common
plugin registry, a browser-facing backend bridge and production integration.
The earlier Python acceptance reader remains a trusted test reference.
**New:** opt-in `--protocol ndjson-v1` emits read progress and results,
`--interactive` receives validated JSON commands on stdin (probe, read_rom,
cancel, get_capabilities), including cancellation between core file writes.
Existing one-shot CLI JSON remains the default. Output bytes, not upstream
ProgressBar display callbacks, drive progress. No candidate selection or
database lookup is claimed in this native stage.

## Agreed web / CLI interaction model (native transport prototype implemented; backend pending)

The Retrode3 binary must remain controllable by our own web backend.
Avoid bundling upstream Arduino menus into the executable. Use one generic
core-capability and job model for Sanni's cores and our own adapters.

**Implemented SNES binary protocol:** see [NDJSON v1 contract](ndjson-protocol-v1.md).
The web frontend must use only currently implemented features and must not
interpret the future examples below as current commands.

**Recommended transport:** opt-in versioned NDJSON (`--protocol ndjson-v1`)
on stdout for machine-readable events, and newline-delimited JSON commands
on stdin for long-lived interactive jobs. stderr is diagnostic text only.
Keep traditional one-shot commands for shell users and compatibility.
The web backend owns a process/job manager and exposes authenticated
HTTP APIs plus SSE (or WebSocket if bidirectional latency requires it).
The browser does **not** launch the binary or access cartridge devices.

Suggested event/command types, to be stabilized in a separate protocol spec:
- `probe_result`: system/core ID, cartridge identity and header, candidate
  list with stable selection IDs, mapper/submapper/mapping, sizes, confidence,
  capabilities and supported overrides.
- `input_required`: choose one identified candidate, mapper, ROM size,
  or another explicitly permitted parameter. Include a session/job ID,
  prompt ID and allowed choices. A timeout or disconnect must not cause
  hidden defaults or writes.
- `command`: `select`, `read_rom`, `cancel`, optionally `resume` when
  independently verified. Validate every command against capabilities.
- `progress`: `job_id`, `phase`, `bytes_done`, `bytes_total`,
  optional bank, rate, percentage and ETA. Report **actually completed
  output bytes**, not inferred address changes. Rate-limit event emission
  so slow hardware is not overwhelmed. Ensure stdout is line-buffered or
  flushed; never mix human logs with NDJSON.
- `result` / `error`: final path, bytes, checksums, verification status,
  stable machine-readable error codes, and job completion state.
- Future `get_capabilities`: discover available cores, safe mapper options,
  input fields, ROM/SRAM operations and hardware-adapter requirements.

For progress in the existing native stage, the most reliable initial
counter is successful bytes written by `OSCR::Storage::File::write()`;
upstream `ProgressBar::advance()` currently advances once per bank
with its own scaling and is not yet suitable as an exact byte counter.
The backend translates `progress` events to SSE, keeping the frontend
independent of the console-specific reader.

### Unknown cartridges / advanced mapper work

- If OSCR finds multiple candidates, show them for explicit user selection.
- If OSCR finds no match, allow a validated advanced form for mapper,
  submapper, ROM size, banking and other supported core-specific choices.
  Do not silently guess a mapper or claim the ROM is verified.
- A future *mapper sweep* is a **separately designed diagnostic mode**, not
  a blind loop through every mapper. Some mapper probes require writes,
  register changes, clock pulses, RAM access or special voltages. Define a
  safe read-only allowlist and hardware capability checks before attempting
  it, preserve per-attempt diagnostics, and avoid overwriting outputs.
- Game save/flash writes must be explicit, separately guarded operations.
  Never mix them into a generic read-only scan.
- Use per-slot process exclusivity, cancellable jobs, clean partial-file
  handling, safe pin/power shutdown and bounded input/output paths.

## Next work, in order

1. Complete the native C++ LoROM physical cross-check against the verified
   Super Turrican reference, if desired.
2. [Done; CI + real hardware] The native CLI supports versioned NDJSON
   with byte-accurate progress, interactive commands, cancellation between
   chunk writes and cleanup, preserving one-shot JSON. Physical hardware
   confirmed progress, result, probe, capabilities, and cancellation; byte
   identity confirmed for the streaming dump.
3. Implement the web backend's job lifecycle, candidate selection and
   progress streaming to the browser, starting with the known SNES path.
4. Integrate the original OSCR CRDB and NES/MD cores through the same
   library/HAL interface; add safe mapper overrides and system capabilities.
5. Build Retrode2-style plugin-adapter support on the same core interface,
   checking actual physical wiring and timing first.
6. Add special-chip and SRAM paths with carefully reviewed electrical
   behavior; validate each on physical cartridges before deployment.

## Hardware adapter identification investigation

See [SNES adapter ID audit](snes-plugin-id-audit.md). Legacy Retrode2
adapters connect via MegaDrive, while many Sanni expansion adapters use
the 62-contact SNES cartridge slot. On Retrode3 3.0 several extension
contacts are unconnected, but they cannot be treated as globally spare:
published community adapter designs repurpose SNES contacts, including
pin 31 for an optional Jaguar-adapter signal. No resistor-ID pin is
selected. Do not build a PCB revision on an assumption of universal
pin availability; establish an exact cross-adapter pin matrix and
voltage/signal safety first.

## Development and Git hygiene

Avoid one commit per edited file. Work on a cohesive change set locally,
run mocks/tests and compile checks first, then commit the verified feature
as a unit. Squash related development commits when merging a finished PR.
Do not rewrite published branch history or force-push without coordination.
`master` remains protected from experimental replacement work.

For a new chat: ask the assistant to fetch this file, `AGENTS.md`, and
the relevant current GitHub source/CI results, then continue the next
pending item. This prevents loss of detail when a conversation fills up.
