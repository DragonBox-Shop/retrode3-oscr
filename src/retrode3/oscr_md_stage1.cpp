// Shared stage-1 MegaDrive ROM probe and read-only byte streaming.
// This is the already physically accepted original-OSCR readWord()/ROM-block
// path, factored out of the legacy CLI for the new dynamic core. Do NOT use
// for 32X, SVP, lock-on or arbitrary mapper writes. Save operations below
// share the generated data reader, with ordinary SRAM or Sonic3 FRAM latch mode.
#include "retrode3/oscr_md_stage1.h"
#include "retrode3/oscr_md_compat.h"
#include "retrode3/read_bus.h"
#include "retrode3-lib.h"

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace OSCR { namespace RetroDe3 {
uint16_t readWord(uint32_t word_address)
{
    retrode3::ReadBus bus;
    return bus.md_word(word_address, retrode3::MdReadMode::Pulse10);
}
}}


namespace retrode3 {
namespace mdstage1 {
namespace {
std::string text(unsigned char const *data, std::size_t start, std::size_t end)
{
    std::string result;
    for (std::size_t i = start; i < end; ++i) {
        unsigned char c = data[i];
        result += c >= 32 && c < 127 ? static_cast<char>(c) : ' ';
    }
    while (!result.empty() && result[result.size() - 1] == ' ') result.resize(result.size() - 1);
    return result;
}
}

Probe probe()
{
    // These are calls to the upstream C++ readWord(), not an independently
    // rewritten header algorithm. Word addresses become byte addresses in HAL.
    unsigned char header[512] = {};
    for (unsigned i = 0; i < 256; ++i) {
        std::uint16_t word = OSCR::Cores::MegaDrive::readWord(i);
        header[2 * i] = static_cast<unsigned char>(word >> 8);
        header[2 * i + 1] = static_cast<unsigned char>(word);
    }
    if (std::memcmp(header + 0x100, "SEGA", 4) != 0)
        throw std::runtime_error("not a standard SEGA MegaDrive header");
    if (header[0x104] == ' ' && header[0x105] == '3' &&
        header[0x106] == '2' && header[0x107] == 'X')
        throw std::runtime_error("32X cartridge unsupported");
    std::string serial = text(header, 0x180, 0x18e);
    if (serial.compare(0, 10, "GM MK-1563") == 0)
        throw std::runtime_error("Sonic & Knuckles lock-on unsupported");
    if (serial.compare(0, 10, "GM MK-1229") == 0 ||
        serial.compare(0, 9, "GM G-7001") == 0)
        throw std::runtime_error("SVP cartridge unsupported");
    std::uint32_t end = (static_cast<std::uint32_t>(header[0x1a4]) << 24)
        | (static_cast<std::uint32_t>(header[0x1a5]) << 16)
        | (static_cast<std::uint32_t>(header[0x1a6]) << 8)
        | header[0x1a7];
    std::size_t size = static_cast<std::size_t>(end) + 1u;
    if (size < 512 || size > 4194304 || size % 2)
        throw std::runtime_error("unsupported ROM size or banked mapping");
    // Sanni's original sanitization helper, called on the extracted name.
    char filename[22] = {};
    OSCR::Cores::MegaDrive::copyToRomName(
        filename, header + 0x150, static_cast<std::uint8_t>(sizeof(filename) - 1));
    Probe result = {size, (static_cast<unsigned>(header[0x18e]) << 8) | header[0x18f],
                    text(header, 0x150, 0x180), serial, text(header, 0x1f0, 0x200),
                    mdsave::parse(header, sizeof(header))};
    return result;
}


void read_rom(Probe const &info, std::size_t size, void *context,
              WriteFn write, CancelledFn cancelled)
{
    if (!write) throw std::runtime_error("MegaDrive output callback missing");
    if (size < 512 || size > 4194304 || (size & 1u) || size > info.size)
        throw std::runtime_error("unsupported linear MegaDrive ROM size");
    retrode3::ReadBus bus;
    unsigned char block[2048];
    for (std::size_t offset = 0; offset < size; offset += sizeof(block)) {
        if (cancelled && cancelled(context))
            throw std::runtime_error("cancelled");
        std::size_t count = size - offset;
        if (count > sizeof(block)) count = sizeof(block);
        bus.md_block(static_cast<std::uint32_t>(offset), block, count,
                     retrode3::MdReadMode::Rom);
        if (write(context, block, count) != 0)
            throw std::runtime_error("MegaDrive host output rejected bytes");
    }
}

SaveProfile save_profile(const Probe &info)
{
    const mdsave::Geometry &g = info.save;
    // Never let a possible Sonic3 cartridge fall back to ordinary SRAM.
    if (info.serial.compare(0, 10, "GM MK-1079") == 0) {
        if (info.serial == "GM MK-1079 -00" && info.size == 0x200000u &&
            g.valid && g.kind == mdsave::Kind::Odd8 &&
            g.start == 0x200001u && g.bytes >= 512u)
            return SaveProfile::Sonic3Fram;
        return SaveProfile::Unsupported;
    }
    // Standard SRAM uses the same bounded enable/disable sequence for
    // both non-overlapping and overlapping ROM windows. No arbitrary writes.
    if (g.valid)
        return SaveProfile::StandardSram;
    return SaveProfile::Unsupported;
}

std::uint32_t save_size(const Probe &info)
{
    const SaveProfile profile = save_profile(info);
    if (profile == SaveProfile::Sonic3Fram)
        return 512u; // FM1208S: 4 kbit; any larger window is a mirror.
    return profile == SaveProfile::StandardSram ? info.save.bytes : 0u;
}

bool same_cartridge(const Probe &a, const Probe &b)
{
    return a.size == b.size && a.checksum == b.checksum &&
        a.title == b.title && a.serial == b.serial && a.region == b.region &&
        a.save.kind == b.save.kind && a.save.advertised == b.save.advertised &&
        a.save.valid == b.save.valid && a.save.start == b.save.start &&
        a.save.end == b.save.end && a.save.bytes == b.save.bytes;
}

namespace {
struct IdentityCrc {
    const retrode3_host_io_v1 *io;
    std::uint32_t crc;
};
int crc_bytes(void *opaque, const void *data, std::size_t count)
{
    IdentityCrc &ctx = *static_cast<IdentityCrc *>(opaque);
    const unsigned char *p = static_cast<const unsigned char *>(data);
    for (std::size_t i = 0; i < count; ++i) {
        ctx.crc ^= p[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            ctx.crc = (ctx.crc >> 1) ^ ((ctx.crc & 1u) ? 0xedb88320u : 0u);
    }
    return 0;
}
int crc_cancel(void *opaque)
{
    IdentityCrc &ctx = *static_cast<IdentityCrc *>(opaque);
    return ctx.io->cancelled(ctx.io->context);
}
// Compare the overlapping portion against its pre-latch ROM bytes. A
// repeated save read alone cannot detect an ignored mapper latch.
struct OverlapCheck {
    const retrode3_host_io_v1 *host;
    std::vector<unsigned char> rom;
    std::size_t limit;
    std::size_t compared;
    bool different;
};
int overlap_cancel(void *opaque)
{
    OverlapCheck &check = *static_cast<OverlapCheck *>(opaque);
    return check.host->cancelled(check.host->context);
}
int collect_rom_overlap(void *opaque, const void *bytes, std::size_t count)
{
    OverlapCheck &check = *static_cast<OverlapCheck *>(opaque);
    const unsigned char *p = static_cast<const unsigned char *>(bytes);
    if (count > check.limit - check.rom.size()) return -1;
    check.rom.insert(check.rom.end(), p, p + count);
    return 0;
}
int compare_save_overlap(void *opaque, const void *bytes, std::size_t count)
{
    OverlapCheck &check = *static_cast<OverlapCheck *>(opaque);
    const unsigned char *p = static_cast<const unsigned char *>(bytes);
    for (std::size_t i = 0; i < count && check.compared < check.rom.size(); ++i)
        if (p[i] != check.rom[check.compared++]) check.different = true;
    return check.host->write(check.host->context, bytes, count);
}
bool latch_mode(SaveProfile profile)
{
    std::uint8_t state = 0xffu;
    const int mode = profile == SaveProfile::Sonic3Fram ?
        MD_MODE_ENSRAM : MD_MODE_SRAM_LATCH;
    if (md_read(0, &state, 1, mode) != 1 || state > 1u)
        throw std::runtime_error("MegaDrive save latch status unavailable; check kernel version");
    return state != 0;
}
void save_latch(SaveProfile profile, bool enable)
{
    // Only the dedicated bounded latch modes are permitted. Never use legacy
    // MD_MODE_TIME (WE strobe) or the uninitialized md_set_mapper buffer.
    std::uint8_t value = enable ? 1u : 0u;
    const int result = profile == SaveProfile::Sonic3Fram ?
        md_enablefram(value) : md_write(0xa130f1u, &value, 1, MD_MODE_SRAM_LATCH);
    if (result != 1 || latch_mode(profile) != enable)
        throw std::runtime_error("MegaDrive save latch or mode readback failed");
}
}

void verify_fram_identity(const Probe &info, const retrode3_host_io_v1 *io)
{
    if (save_profile(info) != SaveProfile::Sonic3Fram || !io || !io->cancelled ||
        latch_mode(SaveProfile::Sonic3Fram) || latch_mode(SaveProfile::StandardSram))
        throw std::runtime_error("invalid Sonic3 FRAM identity or stale latch");
    IdentityCrc ctx = {io, 0xffffffffu};
    read_rom(info, info.size, &ctx, crc_bytes, crc_cancel);
    const std::uint32_t crc = ~ctx.crc;
    // Retail EU, US and Japan/Korea ROMs, MAME / No-Intro identities.
    if (crc != 0x6a632503u && crc != 0x9bc192ceu && crc != 0xf4951d1fu)
        throw std::runtime_error("Sonic3 FRAM ROM identity not approved");
    if (io->cancelled(io->context) || !same_cartridge(info, probe()))
        throw std::runtime_error("cancelled or cartridge changed before FRAM enable");
}

void read_save(const Probe &info, const retrode3_host_io_v1 *io)
{
    const SaveProfile profile = save_profile(info);
    if (profile == SaveProfile::Unsupported || !io || !io->cancelled || !io->write ||
        io->abi_version != RETRODE3_CORE_OPERATION_ABI_V1 ||
        io->struct_size < sizeof(*io))
        throw std::runtime_error("unsupported MegaDrive save or host IO");
    if (io->cancelled(io->context))
        throw std::runtime_error("cancelled");
    if (latch_mode(SaveProfile::Sonic3Fram) || latch_mode(SaveProfile::StandardSram))
        throw std::runtime_error("stale MegaDrive save latch; remove cartridge and reinsert");
    const unsigned type = info.save.kind == mdsave::Kind::Odd8 ? 1u :
        info.save.kind == mdsave::Kind::Even8 ? 2u : 3u;
    const std::uint32_t words = save_size(info) / (type == 3u ? 2u : 1u);
    // Compare only complete overlapping words; skip direct SRAM and FRAM.
    const std::uint32_t rom_words = info.size > 0x200000u ?
        static_cast<std::uint32_t>((info.size - 0x200000u) / 2u) : 0u;
    const std::uint32_t overlap = profile == SaveProfile::StandardSram ?
        (rom_words < words ? rom_words : words) : 0u;
    OverlapCheck check = {io, {}, overlap * (type == 3u ? 2u : 1u), 0u, false};
    retrode3_host_io_v1 capture = {RETRODE3_CORE_OPERATION_ABI_V1, sizeof(capture),
        &check, collect_rom_overlap, overlap_cancel};
    retrode3_host_io_v1 compare = {RETRODE3_CORE_OPERATION_ABI_V1, sizeof(compare),
        &check, compare_save_overlap, overlap_cancel};
    if (overlap)
        OSCR::Cores::MegaDrive::readPackedSram(0x100000u, overlap,
            static_cast<std::uint8_t>(type), &capture);
    // Keep the upstream-generated lane extraction. Pulse10 word reads are
    // essential in FRAM mode: the kernel uses one CE cycle per odd byte.
    // The MD_ROM x16 fast path must not be used for FRAM.
    try {
        save_latch(profile, true);
        OSCR::Cores::MegaDrive::readPackedSram(0x100000u, words,
            static_cast<std::uint8_t>(type), overlap ? &compare : io);
        if (overlap && (check.compared != check.rom.size() || !check.different))
            throw std::runtime_error("SRAM latch did not expose data distinct from overlapping ROM");
    } catch (...) {
        // Even a failed enable may have started a latch pulse. The
        // kernel's per-open presence check rejects cleanup after removal.
        try { save_latch(profile, false); }
        catch (...) { throw std::runtime_error("MegaDrive save read and latch cleanup failed; remove cartridge"); }
        throw;
    }
    save_latch(profile, false);
    if (io->cancelled(io->context))
        throw std::runtime_error("cancelled");
    if (!same_cartridge(info, probe()))
        throw std::runtime_error("MegaDrive cartridge changed during save read");
}

namespace {
struct SaveWriteContext {
    void *host;
    CancelledFn cancelled;
    retrode3_save_progress_v1_fn progress;
    size_t bytes_done;
};
int save_write_cancelled(void *opaque)
{
    SaveWriteContext &ctx = *static_cast<SaveWriteContext *>(opaque);
    return ctx.cancelled(ctx.host);
}
int write_sram_word(void *opaque, uint32_t address, uint16_t data, uint8_t type)
{
    SaveWriteContext &ctx = *static_cast<SaveWriteContext *>(opaque);
    if (address < 0x100000u || address >= 0x108000u) return -1;
    uint8_t bytes[2] = {static_cast<uint8_t>(data >> 8), static_cast<uint8_t>(data)};
    const uint32_t addr = address * 2u + (type == 1u ? 1u : 0u);
    const unsigned size = type == 3u ? 2u : 1u;
    errno = 0;
    const int written = md_write(addr, bytes + (type == 1u ? 1u : 0u), size,
                                 MD_MODE_SRAM_WRITE);
    const int error = errno;
    if (written != static_cast<int>(size)) {
        char detail[192];
        std::snprintf(detail, sizeof(detail),
            "SRAM write at 0x%06X rejected: %s (errno=%d, returned=%d, requested=%u)",
            static_cast<unsigned>(addr),
            written < 0 && error ? std::strerror(error) : "incomplete write",
            error, written, size);
        throw std::runtime_error(detail);
    }
    ctx.bytes_done += size;
    if (ctx.progress && ctx.progress(ctx.host, ctx.bytes_done))
        throw std::runtime_error("SRAM write progress rejected or cancelled");
    return 0;
}
}
void restore_save(const Probe &info, const uint8_t *input, size_t count,
                  void *context, CancelledFn cancelled,
                  retrode3_save_progress_v1_fn progress)
{
    if (save_profile(info) != SaveProfile::StandardSram || !input || !cancelled ||
        count != save_size(info) || !same_cartridge(info, probe()))
        throw std::runtime_error("invalid ordinary SRAM restore plan");
    if (cancelled(context)) throw std::runtime_error("cancelled");
    if (latch_mode(SaveProfile::Sonic3Fram) || latch_mode(SaveProfile::StandardSram))
        throw std::runtime_error("stale MegaDrive save latch; remove cartridge");
    const uint8_t type = info.save.kind == mdsave::Kind::Odd8 ? 1u :
        info.save.kind == mdsave::Kind::Even8 ? 2u : 3u;
    SaveWriteContext write_context = {context, cancelled, progress, 0};
    try {
        save_latch(SaveProfile::StandardSram, true);
        OSCR::Cores::MegaDrive::writePackedSram(0x100000u,
            static_cast<uint32_t>(count / (type == 3u ? 2u : 1u)), type,
            input, count, &write_context, write_sram_word, save_write_cancelled);
    } catch (...) {
        try { save_latch(SaveProfile::StandardSram, false); }
        catch (...) { throw std::runtime_error("SRAM restore and latch cleanup failed; remove cartridge"); }
        throw;
    }
    save_latch(SaveProfile::StandardSram, false);
    if (!same_cartridge(info, probe()))
        throw std::runtime_error("cartridge changed during SRAM restore");
}

void close_slot()
{
    md_close();
}
} // namespace mdstage1
} // namespace retrode3
