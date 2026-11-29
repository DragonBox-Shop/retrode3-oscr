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

## Stage 2: complete mapper inventory and CPU-write dispatch

The inventory was checked mechanically against the pinned upstream top-level
PRG switch (195 distinct cases): 176 FamilyProfile rows, 12 base/public
cases (0, 1, 2, 3, 4, 7, 11, 13, 66, 71, 206, 268) and five private
SMD133 upstream aliases (995-999) cover exactly 193 cases; no extra case
and no missing case except 29 and 74. These are counts of code cases, not
electrically qualified hardware or 193 distinct public mapper IDs.
The categories below are a coverage inventory, not individual trace approval.

| HAL family | Public mapper IDs | Dispatch audit focus |
|---|---|---|
| AddressLatch | 58, 61, 63, 174, 200, 201, 202, 212, 213, 214, 221, 225, 227, 229, 235, 236, 242, 255, 261, 286, 288, 290, 380 | Variable CPU addresses, usually legacy; confirm no data conflict/alias. |
| Bandai | 16, 153, 157, 159 | Direct/low register addresses generally legacy; EEPROM and WRAM protection review. |
| CombinedLatch | 62, 228, 519 | Variable address and data, usually legacy; exact board constraints. |
| CyclicMmc3 | 45 | Dedicated CHR_M2 mode 12 plus cyclic register sequences. |
| Direct | 18, 21, 22, 23, 24, 25, 26, 27, 32, 33, 35, 40, 42, 48, 55, 56, 65, 67, 68, 73, 75, 85, 90, 97, 104, 112, 117, 122, 142, 168, 175, 177, 185, 189, 209, 210, 211, 252, 253, 272, 331, 396, 399 | Legacy or tight CPU writes depending on exact address; 67/75 use explicit mode 14; 252/253 require CRC and 253 PPU overlay write. |
| Expansion | 28 | $5000 may be tight, upper registers depend on address. |
| Fme7 | 69 | $8000 tight, $A000 legacy; RAM selector suppression. |
| Latch | 15, 30, 34, 39, 70, 72, 77, 78, 89, 92, 93, 94, 96, 107, 144, 148, 152, 180, 203, 232, 241 | Conflict-safe register selection; dynamic address often legacy. |
| LowLatch | 31, 36, 38, 41, 43, 46, 50, 79, 80, 82, 86, 87, 91, 111, 113, 114, 120, 125, 140, 146, 162, 163, 178, 182, 184, 207, 240, 246, 312, 319, 446, 470, 552 | Expansion/WRAM overlay windows and upper banks: mostly legacy except exact tight allowlist. |
| Mmc1 | 105, 155 | Serial mode 10 for ROM-only profiles; not electrically SRAM-safe. |
| Mmc2 | 9, 10 | CPU registers and CHR latches; inspect extra /RD pulses in PRG reads. |
| Mmc3 | 64, 76, 88, 95, 118, 119, 154, 158, 165, 195, 224, 245 | Mostly $8000/$8001/$A001 tight; 195 overlay PPU write; 224 expansion window, 165 latch. |
| Mmc5 | 5 | Reviewed $5100/$5101/$5114/$5115/$5127/$5130 tight; no RAM protect writes. |
| Namco | 19, 532 | ROM-only $E000/$E800 legacy; upstream separate RAM-safe primitive. |
| OuterMmc3 | 12, 37, 44, 47, 49, 52, 115, 116, 126, 134, 176, 196, 248, 315, 351, 366, 422, 534 | Inner MMC3 tight; outer register address-dependent; $6800/other windows legacy. |
| PulseM2 | 57, 59, 226, 237, 289, 314, 332 | Dedicated modes 17/18/19 plus ordinary reads where required; source compared, capture pending. |
| Reset | 60, 233 | Mode 60/233 reset ioctl plus 233 conflict-safe CPU writes; reset duration and slot gating pending. |

Base cases: 0/13 are ROM-only without mapper writes; 1 MMC1 serial;
2/3/7/11/66/71 discrete latch; 4/206 MMC3-style; 268 SMD133.
Aliases 995-999 must only be selected internally for approved 268 submappers.

### Findings and isolated fixes

- SMD133 submapper 2: HAL routes physical outer register writes to
  $7000-$7003 (the existing mock checks this). Kernel develop tight
  allowlist has $5000-$5003 and $6000-$6003, but no $7000-$7003.
  These four writes silently use the legacy sleeping GPIO path.
  Add the existing $7000-$7003 addresses to the qualified path, keep
  ROMSEL inactive, retain the runtime A/B switch; no new write permission.
- Legacy NES writes checked copy_from_user after the strobe. Reject
  failed copies before dispatch for all legacy NES modes; explicit
  pulse/register modes already copy before writing. Tight qualification
  now checks the WE descriptor array and excludes FRAM mode.
- Both fixes in [kernel e5df5ab](https://github.com/DragonBox-Shop/retrode3-kernel/commit/e5df5ab636c7b4d0525786fadb3e0bcf87793a83)
  on feature/nes-chr-timing-audit. The previous CHR fix is its parent.
  No native kernel build or hardware test yet.
- MMC1 E000 ordinary mode 10 remains intentionally distinct from the
  short SRAM-safe upstream strobe; battery-backed MMC1 remains blocked.
  Other legacy address-dependent writes (e.g. VRC/Namco and outer MMC3
  $6800) need family-specific timing review, not blanket fast-path
  expansion. Some boards may require different setup/hold semantics.
- Pulse source review: 57/226/289/332 reselect per 512-byte block;
  237/314 use pulse writes followed by ordinary PRG reads; 59 uses a
  separate address-only strobe. Keep these distinctions. Compare the
  physical waveform (including slot enable and cleanup) before release.
- Remaining high-priority review: ordinary PRG read toggles shared
  PPU /RD; confirm cartridge-side effect with the hardware schematic
  and capture. Check read-latch boards, bus-conflict scans and
  write/reset transitions between syscalls; do not assume that slot
  deselection leaves M2 at the SoC pin's programmed level.

Next: individual register/data and trace audit for each family;
compile the isolated kernel module, validate safe waveforms and
CRC regressions. Source inventory is complete; electrical audit is not.

## Stage 3: read-side effects and MMC2/MMC4

- The pinned AVR read_prg_byte (both variants) samples CPU data with M2
  high and ROMSEL selected, without asserting PPU /RD. Kernel normal
  PRG mode 10 (fast and legacy) calls PINK_PRG -> read_half(bus,1),
  which asserts raw shared PB7 /RD, waits 1 us, samples PA8..15, releases
  /RD. The fast address implementation does not remove this extra pulse.
  Dedicated PRG pulse mode 17 already samples the CPU lane directly.
- MMC2 mapper 9: lower latch changes at PPU $0FD8/$0FE8; MMC4 mapper 10
  changes throughout $0FD8-$0FDF/$0FE8-$0FEF. Upper latch has its own
  $1FD8/$1FE8 ranges. See https://www.nesdev.org/wiki/MMC4 and
  https://forums.nesdev.org/viewtopic.php?p=305972.
- Upstream CHR cases 9/10 program B000 (FD) and C000 (FE) to the same
  page before streaming $0000-$0FFF; a latch transition within the
  page therefore cannot change the selected ROM bank. HAL preserves
  both writes and the 512-byte block order. The old mock ignored the
  FE register entirely. Model the lower latch transitions and both
  possible initial states; assert full payload, exact write order,
  ordinary CHR block sequence and absence of explicit pulse modes.
  This models the window actually used by the dump, not a full emulator.
- Mapper 165: existing HAL patch sets both upper CHR selectors (R2/R4)
  to the same ROM page, and the existing mock models upper latch changes.
  Mapper 175: explicit single $FFFC vector read bypasses the conflict
  scan cache. No new generated algorithm patch justified by this review.
- Shared PB7 /RD on CPU reads remains a confirmed source-level
  discrepancy, not a confirmed cartridge-side waveform: board schematic
  is a binary PDF in retrode3-hardware, plugin netlist is absent there.
  Do not assume the shared signal is independent of CPU data-buffer
  direction or enable. Compare a CPU read with and without PB7 pulses
  only under controlled hardware conditions; verify voltage/level
  shifter direction and full PRG CRC, then scope cartridge PPU /RD.
- No production HAL or kernel timing changed in this stage. Native
  tests have not run here. Hardware validation and the rest of the
  family audit remain pending.

## Stage 4: MMC3 / outer MMC3 physical register dispatch

The pinned common PRG/CHR switches, generated patch reasons and
outer_mmc3_write/cyclic_mmc3_write were reviewed for shared primitives
and physical register selection. Existing changes to upstream are
intentional, not timing fixes: mapper 47 data-latch correction,
126 CHR order, 315 outer PRG bits, 196 rewired data port,
245 two CHR selectors, 224/268 physical window filtering,
45 cyclic initialization, 165/195 overlay/latch handling.

| Physical port | Profiles using it in outer MMC3 policy | Previous timing |
|---|---|---|
| 8000/8001/A001 | common inner MMC3 / gated latch | tight |
| 5000-5003 | 351, 224, 268 | tight |
| 6000-6003 | 37, 45, 47, 49, 52, 115, 134, 248, 268 | tight |
| 7000-7003 | 268.2 | fixed in previous experiment |
| 8002/8004 | 196.1/196.2 | legacy |
| 4100/4132 | 116/12 | legacy |
| 5FF0-5FF3 | 176 | legacy |
| 6800/6803 | 49, 126, 315, 422, 534 (6803 init only 126/422/534) | legacy |
| 6800/6810/6820/6830 | 366 | legacy |

The 13 additional addresses are now qualified for the existing native
timing primitive on the experimental kernel branch:
[9823bea](https://github.com/DragonBox-Shop/retrode3-kernel/commit/9823bea801dc9e74d7c46d044f9b3980264347d3).
No change in userspace write permissions or mapper algorithms. The
kernel dispatch is address-based, so other mapper writes at the same
addresses also change waveform; test those overlaps. Legacy fallback
remains for unqualified topology or disabled short M2. Actual need
for shorter M2 low on these boards is not established by code review.

RAM gate review: ordinary MMC3 suppresses A001=80; 37/47/49/52/126/
422/534/315 deliberately use it for the board's outer latch, 44 uses
80-87 as the bank register, and 45 retains the upstream CHR-phase
unlock. 176/366 and 165/195/224 explicitly write zero in their reviewed
initialization paths; 245 omits the upstream enable. Adapter battery
restrictions remain unchanged. Strengthened logical regression for
exact physical outer-port sets and A001 writes, complementing the
existing full payload and 176/196/366 exact write traces. Native tests
and electrical proof pending; no claim that every board is qualified.

Next review: common CPU writes outside the timing allowlist, notably
MMC1 serial timing and direct VRC/Namco registers; keep special
register strobes separate and do not relax battery restrictions.

## Stage 5: develop integration and MMC1 serial review

User requested normal develop package testing instead of a separate
feature branch. Kernel develop was fast-forwarded from 3c6237d to
9823bea, bringing in cfc284e, e5df5ab and 9823bea unchanged. The
previous branch-isolation notes are historical. Master remains
unchanged; no build or hardware qualification is implied.

MMC1 (1, 155) and NES-EVENT (105) use five LSB-first serial writes.
The current HAL maps all of them to ordinary NES_PRG mode 10,
including upstream write_reg_byte at E000. The generator's existing
512 KiB patch selects the outer 256 KiB bank once per bank, and
its CHR patch explicitly restores 8 KiB mode; retain those
hardware-tested logical sequences. Strengthen the existing MMC1
geometry matrix to assert every actual address, serial bit and mode,
including 512 KiB upper selection and CHR mode initialization.

Physical dispatch is mixed: 8000 uses short M2 on qualified X1600,
A000/E000 use legacy GPIO. The latter is not equivalent to upstream's
special SRAM-safe E000 strobe: AVR PORTF changes M2 and ROMSEL in
the same register write, whereas X1600 uses PC26 and PA31 on separate
banks. Existing NES_REG mode is restricted to 67/75, not an approved
MMC1 save-safe operation. Do not silently substitute it, expand the
battery allowlist or claim the requested ~33 ns skew. Preserve the
current tested ROM-only protocol pending waveform and CRC regression.
Measure M2/ROMSEL skew, setup/hold and dummy read cycle across serial
writes, and test SRAM preservation on backed-up expendable hardware
before any battery support expansion.

Namco 19/532 uses upstream write_ram_byte at E000/E800 for mapper
registers, not an actual save write. Its ordinary CPU mode is a
logical match but electrical timing is unverified. Keep its nonbattery
restriction; review 210 separately. Next: VRC and Namco direct ports,
then discrete bus-conflict scans. Native test execution pending.

## Stage 6: VRC and Namco direct-register review

Pinned PRG/CHR loops compared for 21/22/23/24/25/26/27/73/75/85,
252/253, 19/532 and 210. The geometry and submapper gates remain
unchanged. 21.1 uses B002, 22 uses shifted CHR values, 23 resolves
its known wiring instead of the upstream ROM-date heuristic, 24/26
share B003/D000, 75 retains explicit NES_REG E000 and 85.1
uses A000/A008 through D000/D008. 252/253 retain catalog CRC and
overlay handling; no additional RAM accesses.

Mapper 25: upstream 9005/B00A are combined aliases, not incorrect
bank algorithms. For the two approved NES2 variants emit canonical
physical addresses 9001/B002 (VRC4b) or 9004/B008 (VRC4d).
The original bank loop and data remain unchanged. Reject wrong
phase and out-of-range PRG values. Mock enforces physical variant.
Reference: https://www.nesdev.org/wiki/NES_2.0_submappers.

Mapper 210: N175/340 do not have N163's CHR-RAM overlay. Suppress
the inherited E800=C0 CHR-phase write, which actually selects
PRG bank zero on these ASICs. Keep E000/E800 PRG bank pairs and
8000 CHR selection; no C000 RAM enable. Tighten phase/geometry
checks. Reference: https://www.nesdev.org/wiki/INES_Mapper_210.

Mapper 19/532: retain the special upstream 64 E000 initial writes,
PRG bank selection, 65 E800=C0 writes and eight CHR selectors.
E800 disables nametable RAM overlay for CHR pages E0-FF on N163.
Do not confuse with 210. Tighten phase/geometry validation of both
helpers and assert entire register trace in mock tests; no F800
or 4800 chip RAM accesses. Reference: https://www.nesdev.org/wiki/Namco_163.

Exact sequence assertions also cover 21/25/85/210. Ordinary VRC
and Namco ports still use a mix of tight and legacy kernel timing.
Do not extend the short-M2 dispatch to every direct port without
specific need and measurement; especially Namco's upstream
write_ram_byte has a distinct post-M2 hold. No kernel changes in
this stage, no expansion of battery support, native tests pending.
Next: discrete conflict-safe reads/writes and address masks.

## Stage 7: discrete bus-conflict searches

NESdev documents equal ROM/CPU data as a safe way to avoid contention
(https://www.nesdev.org/wiki/Bus_conflict). The HAL's fixed-window
preflight for 2/30 and 3, current-bank searches for 7/11/66/71 and
data latches, address masks for 15/232/104/122/331/396, and exact
address/current-byte handling for address-only boards preserve this
principle. Cache invalidation after emitted bank changes is retained.

Actual bug in the pinned upstream search loops: busConflict was set
once outside the bank loop and cleared on a match, so after the first
success a later missing value could silently skip selection and dump
the previous bank. The 2/30 fixed-bank preflight mitigated this for
normal stable ROMs, but 94 and the shared CHR cases had no equivalent
complete preflight across current PRG mappings. Three deterministic
patches reset the flag per bank, reject any miss without a fallback
write, and bound the 2/30 scan to the actual 16 KiB fixed window
($C000-$FFFF, not 32 KiB). Upstream bank loops and ordering unchanged.

Mock now optionally logs every attempted write before validation,
including rejected writes. Late-miss fixtures for 94 (missing value
4 in fixed bank) and 66 (missing CHR value 1 after successful PRG
and first CHR bank) require an error, no final ROM, and only the
preceding valid write attempts. Existing first-miss tests assert no
attempts as well as no successful writes. The 39 pinned patch
anchors were checked sequentially against extracted source;
native generator/build/CLI tests have not run here.

No new write permissions, no kernel timing change, no relaxation
of battery guards. Combined address+data latch boards 62/228/519
require their exact address and data, unlike address-only latches.
Their independent board-level contention behavior is not established
by the mock, and public board documentation was not retrieved in this
pass. Keep this as an open electrical validation item; do not
relocate writes or arbitrarily substitute matching data. Next:
pulse/reset mapper sequencing and remaining shared bus transitions.

## Stage 8: pulse and reset primitives

Compared pinned write_prg_pulsem2, read_prg_pulsem2, read_chr_pulsem2,
dumpCHR_M2 and write_reg_m59 with the Linux dispatch. Existing HAL
uses modes 17/18 for explicit trains, 12 for mapper 45 CHR single
pulses, 19 for mapper 59 address-only writes. Preserve the existing
per-block bank re-selection and ordinary reads for 237/314. No new
bank algorithms or register permissions.

Kernel develop [db49aec](https://github.com/DragonBox-Shop/retrode3-kernel/commit/db49aec620c488f12eb594416ee4e69b7c610e13):
successful train writes now release ROMSEL before lowering M2 at
the end of the second eight-cycle train, as upstream does. Failed
trains lower M2 first. Idle cleanup releases PPU strobes before
changing address, checks descriptors and leaves the cache dirty
on failure. See kernel NES_CHR_TIMING_AUDIT.md for edge inventory.

Logical rising-edge counts, excluding slot select and entry/exit
idle establishment: PRG train read 10, CHR train read 11, CHR_M2
one, train write 21, address-only write zero. These are counts of
requested transitions from source, not a measured electrical trace.

Reset mapper 60: generated explicit resets maintain PRG/CHR cyclic
alignment, whole catalog CRC required; existing tests exercise
four initial states and unavailable/stuck reset. Mapper 233:
signature guards before chip reads, bounded reset count, existing
tests cover both starting chips and bad signature. The 100 ms
M2-low ioctl and 1-2 ms recovery remain empirical pending hardware.
No reset duration or mapper approval change. Existing card-detect
epoch check applies to reset; normal transfer hotplug and CE
gating need separate physical review.

Added mock error injection for explicit read modes and regression
that failed 12/17/18 reads and a failed mode-19 write terminate
without ordinary fallback or published output. Native tests have
not run here. The kernel's CE select/deselect may gate M2 or other
signals at the adapter: logic analyzer and plugin schematic still
required. Next: shared-bus selection/idle and inter-syscall timing,
then build and regression execution. Master remains unchanged.

## Stage 9: shared bus and transfer boundaries

Kernel develop [5c44004](https://github.com/DragonBox-Shop/retrode3-kernel/commit/5c440045b45c6bef6eebc9927e06699a676a0e87):
plain NES PRG/CHR read paths now deassert ROMSEL at the last
address, release both PPU strobes, restore CPU read/data input
and M2 high before deselecting. The same helper handles plain
read/write errors. No intentionally added M2 pulse. Successful
write and dedicated pulse/reset paths retain their existing idle
sequence. Extra per-block GPIO overhead needs benchmarking.

The kernel scopes physical selection to each syscall. DTS uses
separate CE (PB24) and M2 (PC26) pins. A SoC M2-high request is
not proof that M2 stays high at the cartridge when CE is inactive
or other slots use the shared bus. No continuous selection or
kernel lock across userspace calls introduced. The CLI's BusLock
covers the operation; OpenCore::~OpenCore invokes release, which
calls close_slot/nes_close. The library caches the fd during the
operation, so a detected removal/reinsert now invalidates it
rather than reopening mid-dump. Every scoped NES access checks
detect and open epoch before/after. 50 ms polling cannot guarantee
detection of shorter removal/reinsert intervals. No claim of
electrical hotplug safety.

### Next acceptance sequence

1. Build normal develop OSCR package and execute the full native
   regression suite (including production module, generator and
   mock; verify all recent unexecuted tests).
2. Compile only retrode3.ko in the prepared target kernel tree
   using existing MIPS32R2 little-endian configuration and
   Module.symvers, or normal develop package builder. No full
   kernel build solely for driver changes.
3. On target, record installed package versions, kernel vermagic
   and module parameters. Keep a recoverable original module/SD
   card. Compare known ROM CRCs and timings (NROM, MMC1 nonbattery,
   MMC3, SMD133 Metal Storm, available other families). Test ordinary
   and special reads separately; use expendable hardware for writes.
4. Capture cartridge-side M2, ROMSEL, CE, CPU R/W, PPU RD/WR at
   start/end of reads and writes, across 512-byte boundaries,
   USB/controller activity and removal. Verify PRG extra RD pulse
   and adapter CE gating before removing/changing either.
5. Remaining unresolved family-specific assumptions (combined
   address/data latches 62/228/519, battery protection, physical
   reset thresholds and 29/74 hardware blocks) remain explicit
   release gates. Source review is not electrical qualification.

No build or tests executed in this stage. Master unchanged.
