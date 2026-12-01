#pragma once

// Shared read-only MegaDrive stage-1 logic used by both the legacy physical
// acceptance executable and the new dynamically loadable core adapter.
// Sanni's pinned readWord()/copyToRomName() are linked in from the
// generated original-OSCR archive. Save reads use a bounded latch control.
#include <cstddef>
#include <string>
#include "retrode3/oscr_md_save.h"
#include "retrode3/core_save_v1.h"

namespace retrode3 {
namespace mdstage1 {

struct Probe {
    std::size_t size;
    unsigned checksum;
    std::string title;
    std::string serial;
    std::string region;
    mdsave::Geometry save;
};

typedef int (*WriteFn)(void *context, void const *data, std::size_t count);
typedef int (*CancelledFn)(void *context);

// Probe only standard direct-mapped MegaDrive ROMs of 512 B..4 MiB.
// Reject 32X, SVP, Sonic & Knuckles lock-on, invalid size and mapping.
Probe probe();

// Byte streaming uses the already physically accepted MD_MODE_ROM kernel
// block reader. The caller owns output storage, CRC32, progress and cancel.
void read_rom(Probe const &info, std::size_t size, void *context,
              WriteFn write, CancelledFn cancelled);

// Ordinary SRAM uses one latch/read/unlatch sequence for all ROM sizes.
// Sonic3 FRAM requires a known ROM CRC and its dedicated kernel read mode.
enum class SaveProfile { Unsupported, StandardSram, Sonic3Fram };
SaveProfile save_profile(const Probe &info);
std::uint32_t save_size(const Probe &info);
bool same_cartridge(const Probe &a, const Probe &b);
void verify_fram_identity(const Probe &info, const retrode3_host_io_v1 *io);
void read_save(const Probe &info, const retrode3_host_io_v1 *io);
void restore_save(const Probe &info, const uint8_t *input, size_t count,
                  void *context, CancelledFn cancelled,
                  retrode3_save_progress_v1_fn progress = nullptr);

// Always close the physical MegaDrive slot after an operation.
void close_slot();

} // namespace mdstage1
} // namespace retrode3
