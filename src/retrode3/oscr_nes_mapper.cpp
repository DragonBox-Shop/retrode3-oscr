// Runtime approval and HAL for automatically generated Sanni NES switches.
// No local ROM banking loops. Unsupported hardware primitives fail closed.
#include "retrode3/oscr_nes_mapper.h"
#include "retrode3/oscr_nes_compat.h"
#include "retrode3/read_bus.h"
#include "retrode3-lib.h"
#include <cstring>
#include <cstdlib>
#include <stdexcept>

namespace retrode3 { namespace nesmapper {
namespace {
bool power_two(unsigned n) { return n && !(n & (n - 1)); }
void check_cancel(const retrode3_host_io_v1 *io)
{
    if (!io || !io->cancelled || io->cancelled(io->context))
        throw std::runtime_error("cancelled");
}
// The kernel's NES_MODE_PRG implements a normal CPU write cycle and
// derives ROMSEL from A15. Below $8000 this is NOT a PRG-ROM access.
// Keep the address spaces distinct; only reviewed mapper policies below
// may authorize a low CPU address. Never fall back to NES_MODE_RAM/WRAM.
enum class CpuRegisterSpace { Prg, Expansion, WramOverlay };
void cpu_mapper_register(CpuRegisterSpace space, uint16_t address, uint8_t data)
{
    const bool valid = space == CpuRegisterSpace::Prg ? address >= 0x8000u :
        space == CpuRegisterSpace::Expansion ? address >= 0x4020u && address < 0x6000u :
        address >= 0x6000u && address < 0x8000u;
    if (!valid)
        throw std::runtime_error("NES mapper register address rejected");
    if (nes_write(address, &data, 1, NES_MODE_PRG) != 1)
        throw std::runtime_error("NES mapper register write failed");
}
void prg_register(uint16_t address, uint8_t data)
{
    cpu_mapper_register(CpuRegisterSpace::Prg, address, data);
}
void mmc1_register(uint16_t address, uint8_t data)
{
    // MMC1 serial register writes are required by *ordinary ROM reads*,
    // including CHR-ROM. Keep this separate from the experimental gates
    // for other NES mappers; never permit writes below $8000.
    if (address != 0x8000u && address != 0xa000u &&
        address != 0xe000u)
        throw std::runtime_error("invalid MMC1 register address");
    if (nes_write(address, &data, 1, NES_MODE_PRG) != 1)
        throw std::runtime_error("MMC1 serial register write failed");
}
void safe_conflict_addresses(uint16_t begin, unsigned count,
                             uint16_t *addresses, const retrode3_host_io_v1 *io)
{
    // UxROM/CNROM register writes share the ROM bus. A value written at an
    // address whose ROM byte differs may be ANDed by bus contention. Scan
    // the FIXED bank first, and refuse any missing value (no unsafe fallback).
    if (count > 32) throw std::runtime_error("too many NES conflict banks");
    bool found[32] = {};
    unsigned remaining = count;
    ReadBus bus;
    uint8_t block[512];
    for (unsigned addr = begin; addr < 65536u && remaining; addr += 512u) {
        check_cancel(io);
        bus.nes_block(static_cast<uint16_t>(addr), block, sizeof(block),
                      NesSpace::Prg);
        for (unsigned j = 0; j < 512; ++j) {
            unsigned value = block[j];
            if (value < count && !found[value]) {
                found[value] = true;
                addresses[value] = static_cast<uint16_t>(addr + j);
                --remaining;
            }
        }
    }
    if (remaining)
        throw std::runtime_error("bus-conflict-safe address not found; no NES writes");
}
uint16_t safe_register_address(uint16_t begin, uint8_t value, const retrode3_host_io_v1 *io,
                               unsigned address_mask = 0u, unsigned address_bits = 0u)
{
    // Reusable conflict-safe register primitive for boards with ROM on
    // the write bus. Search only the board's decoded register window,
    // using the CURRENT bank, never the bank about to be selected.
    ReadBus bus;
    uint8_t block[512];
    for (unsigned addr = begin; addr < 65536u; addr += sizeof(block)) {
        check_cancel(io);
        bus.nes_block(static_cast<uint16_t>(addr), block, sizeof(block),
                      NesSpace::Prg);
        for (unsigned j = 0; j < sizeof(block); ++j)
            if (block[j] == value && ((addr + j) & address_mask) == address_bits)
                return static_cast<uint16_t>(addr + j);
    }
    throw std::runtime_error("NES bus-conflict-safe register address not found");
}

// The active context is scoped to one CLI operation (the CLI owns the bus lock).
struct GeneratedContext {
    unsigned mapper;
    unsigned submapper;
    bool smd_initialized;
    bool smd_no_prg_ram;
    const retrode3_host_io_v1 *io;
    unsigned cache_base;
    uint8_t cache[512];
    bool cache_valid;
    unsigned register_select;
    unsigned prg_kib, chr_kib;
    bool chr_phase;
    bool outer_initialized;
    unsigned cyclic_index;
    unsigned reset_count;
};
GeneratedContext *active = NULL;
struct ContextScope {
    explicit ContextScope(GeneratedContext &c) {
        if (active) throw std::runtime_error("nested NES generated read");
        active = &c;
    }
    ~ContextScope() { active = NULL; }
};
GeneratedContext &context()
{
    if (!active) throw std::runtime_error("no NES generated read context");
    check_cancel(active->io);
    return *active;
}
unsigned exponent(unsigned kib, unsigned unit)
{
    unsigned n = 0;
    for (unsigned v = kib / unit; v > 1; v >>= 1) ++n;
    return n;
}
void unsupported()
{
    throw std::runtime_error("NES upstream hardware primitive not approved");
}
}
// Conservative, power-of-two geometry bounds, not support for every variant.
// All banking algorithms are generated from the pinned Sanni source.
const FamilyProfile *family_profiles(std::size_t &count)
{
    static const FamilyProfile profiles[] = {
        {252, "Waixing VRC4 (ROM read, catalog CRC required)", "waixing252", RegisterFamily::Direct, 256, 256, 128, 128},
        {253, "Waixing VRC4 switchable overlay (catalog CRC required)", "waixing253", RegisterFamily::Direct, 256, 256, 512, 512},
        {60, "Reset multicart (catalog CRC required)", "reset60", RegisterFamily::Reset, 32, 64, 16, 32},
        {233, "42-in-1 reset multicart (two chips)", "reset233", RegisterFamily::Reset, 1024, 1024, 0, 0},
        {9, "MMC2", "mmc2", RegisterFamily::Mmc2, 128, 128, 128, 128},
        {10, "MMC4", "mmc4", RegisterFamily::Mmc2, 128, 256, 64, 128},
        {64, "RAMBO-1", "rambo1", RegisterFamily::Mmc3, 64, 128, 64, 256},
        {69, "Sunsoft FME-7 / 5B", "fme7", RegisterFamily::Fme7, 128, 256, 128, 256},
        {76, "Namco 109", "namco109", RegisterFamily::Mmc3, 128, 128, 128, 128},
        {88, "Namco 118", "namco118", RegisterFamily::Mmc3, 128, 128, 128, 128},
        {95, "Namco 118 (mirroring)", "namco118", RegisterFamily::Mmc3, 128, 128, 32, 32},
        {118, "TxSROM", "txsrom", RegisterFamily::Mmc3, 128, 256, 128, 128},
        {119, "TQROM", "tqrom", RegisterFamily::Mmc3, 128, 128, 64, 64},
        {165, "Waixing MMC3/MMC2 hybrid (ROM only)", "waixing165", RegisterFamily::Mmc3, 256, 512, 128, 256},
        {195, "Waixing FS303 (no battery, switchable CHR overlay)", "waixing195", RegisterFamily::Mmc3, 512, 512, 256, 256},
        {154, "Namco 118 (single-screen)", "namco118", RegisterFamily::Mmc3, 128, 128, 128, 128},
        {158, "RAMBO-1 (mirroring)", "rambo1", RegisterFamily::Mmc3, 128, 128, 128, 128},
        {18, "Jaleco SS88006", "ss88006", RegisterFamily::Direct, 128, 128, 128, 256},
        {22, "Konami VRC2a", "vrc2a", RegisterFamily::Direct, 128, 128, 128, 128},
        {24, "Konami VRC6a", "vrc6a", RegisterFamily::Direct, 256, 256, 128, 256},
        {26, "Konami VRC6b", "vrc6b", RegisterFamily::Direct, 128, 256, 64, 128},
        {32, "Irem G-101", "g101", RegisterFamily::Direct, 256, 256, 128, 128},
        {33, "Taito TC0190", "tc0190", RegisterFamily::Direct, 128, 256, 128, 256},
        {48, "Taito TC0190/TC0350", "tc0350", RegisterFamily::Direct, 128, 256, 128, 256},
        {65, "Irem H3001", "h3001", RegisterFamily::Direct, 128, 256, 128, 256},
        {68, "Sunsoft 4", "sunsoft4", RegisterFamily::Direct, 128, 128, 128, 256},
        {112, "NTDEC ASDER", "asder", RegisterFamily::Direct, 64, 256, 64, 256},
        {117, "Future Media", "futuremedia", RegisterFamily::Direct, 128, 256, 128, 256},
        {70, "Bandai 74161/32", "bandai-latch", RegisterFamily::Latch, 64, 128, 128, 128},
        {89, "Sunsoft 2", "sunsoft2", RegisterFamily::Latch, 128, 128, 128, 128},
        {152, "Bandai 74161/32 (mirroring)", "bandai-latch", RegisterFamily::Latch, 32, 128, 8, 128},
        {180, "UNROM (fixed first bank)", "unrom-fixed-first", RegisterFamily::Latch, 128, 128, 0, 0},
        {241, "32K latch", "mapper241", RegisterFamily::Latch, 64, 512, 0, 0},
        {21, "Konami VRC4a", "vrc4a", RegisterFamily::Direct, 256, 256, 128, 128},
        {25, "Konami VRC4b/d", "vrc4", RegisterFamily::Direct, 64, 256, 32, 256},
        {28, "Action 53", "action53", RegisterFamily::Expansion, 32, 1024, 0, 0},
        {30, "UNROM 512 (ROM read)", "unrom512", RegisterFamily::Latch, 64, 512, 0, 0},
        {78, "Irem 74HC161/32", "mapper78", RegisterFamily::Latch, 128, 128, 128, 128},
        {85, "Konami VRC7b", "vrc7b", RegisterFamily::Direct, 128, 256, 128, 256},
        {94, "UN1ROM", "un1rom", RegisterFamily::Latch, 128, 128, 0, 0},
        {210, "Namco 175/340", "namco175-340", RegisterFamily::Direct, 128, 256, 128, 256},
        {5, "MMC5", "mmc5", RegisterFamily::Mmc5, 128, 512, 128, 512},
        {16, "Bandai FCG / LZ93D50", "bandai-fcg", RegisterFamily::Bandai, 128, 256, 128, 256},
        {19, "Namco 163", "namco163", RegisterFamily::Namco, 128, 256, 128, 256},
        {532, "CHINA_ER_SAN2 (legacy Namco 163 alias)", "namco163", RegisterFamily::Namco, 256, 256, 256, 256},
        {331, "NewStar 12-in-1 / NS03", "newstar331", RegisterFamily::Direct, 128, 512, 128, 512},
        {224, "Jncota KT-008 / Mindkids (ROM only)", "mindkids224", RegisterFamily::Mmc3, 256, 1024, 0, 256},
        {175, "Kaiser KS-122", "kaiser175", RegisterFamily::Direct, 256, 256, 128, 128},
        {246, "C&E G0151-1 (ROM only)", "ce246", RegisterFamily::LowLatch, 512, 512, 512, 512},
        {27, "VRC4 derivative", "mapper27", RegisterFamily::Direct, 32, 32, 8, 8},
        {90, "J.Y. Company ASIC", "jy-asic", RegisterFamily::Direct, 128, 512, 128, 512},
        {148, "Sachen SA-008-A / Tengen", "sachen-latch", RegisterFamily::Latch, 32, 32, 16, 64},
        {153, "Bandai LZ93D50 + WRAM (ROM only)", "bandai153", RegisterFamily::Bandai, 512, 512, 0, 0},
        {159, "Bandai LZ93D50 + X24C01 (ROM only)", "bandai159", RegisterFamily::Bandai, 128, 256, 128, 256},
        {157, "Bandai Datach (ROM read)", "datach", RegisterFamily::Bandai, 256, 256, 0, 0},
        {35, "J.Y. Company ASIC with WRAM", "jy-asic", RegisterFamily::Direct, 512, 512, 256, 256},
        {168, "RacerMate Challenge II (ROM only)", "racermate168", RegisterFamily::Direct, 64, 64, 0, 0},
        {245, "Waixing F003 (ROM only)", "waixing245", RegisterFamily::Mmc3, 512, 1024, 0, 0},
        {209, "J.Y. Company ASIC", "jy-asic", RegisterFamily::Direct, 128, 512, 128, 512},
        {211, "J.Y. Company ASIC", "jy-asic", RegisterFamily::Direct, 128, 512, 128, 512},
        {52, "BMC Mario 7-in-1 (MMC3)", "mmc3-52", RegisterFamily::OuterMmc3, 512, 512, 512, 512},
        {446, "Mindkids SMD172B FPGA (supervisor ROM read)", "smd172b", RegisterFamily::LowLatch, 512, 1024, 0, 0},
        {43, "YS-612 FDS conversion", "fds43", RegisterFamily::LowLatch, 80, 80, 8, 8},
        {126, "TEC9719 (swapped CHR lines)", "tec9719-126", RegisterFamily::OuterMmc3, 128, 512, 128, 512},
        {422, "TEC9719 / ING003C", "tec9719-422", RegisterFamily::OuterMmc3, 128, 512, 128, 512},
        {534, "ING-022", "ing022", RegisterFamily::OuterMmc3, 128, 512, 128, 512},
        {315, "BMC-830134C (MMC3 mode)", "bmc830134c", RegisterFamily::OuterMmc3, 128, 256, 128, 256},
        {12, "MMC3 with extended CHR", "mmc3-outer", RegisterFamily::OuterMmc3, 256, 256, 512, 512},
        {37, "Nintendo 3-in-1", "mmc3-outer", RegisterFamily::OuterMmc3, 256, 256, 256, 256},
        {44, "MMC3 7-in-1", "mmc3-outer", RegisterFamily::OuterMmc3, 1024, 1024, 1024, 1024},
        {47, "Nintendo 2-in-1", "mmc3-outer", RegisterFamily::OuterMmc3, 256, 256, 256, 256},
        {49, "MMC3 Super HIK", "mmc3-outer", RegisterFamily::OuterMmc3, 512, 512, 512, 512},
        {115, "Kasheng MMC3", "mmc3-outer", RegisterFamily::OuterMmc3, 128, 512, 128, 512},
        {116, "Somari hybrid (MMC3 mode)", "mmc3-outer", RegisterFamily::OuterMmc3, 128, 256, 128, 512},
        {134, "MMC3 T4A54A", "mmc3-outer", RegisterFamily::OuterMmc3, 512, 512, 512, 512},
        {248, "Kasheng MMC3 alias", "mmc3-outer", RegisterFamily::OuterMmc3, 128, 512, 128, 512},
        {351, "Techline XB multicart", "mmc3-outer", RegisterFamily::OuterMmc3, 512, 512, 512, 512},
        {31, "NSF cartridge / Mapper 31", "nsf-cart", RegisterFamily::LowLatch, 32, 1024, 0, 0},
        {38, "Bit Corp PCI556", "bitcorp38", RegisterFamily::LowLatch, 128, 128, 32, 32},
        {58, "Address latch multicart", "multicart58", RegisterFamily::AddressLatch, 128, 128, 64, 64},
        {61, "NTDEC / GS-2017 multicart", "multicart61", RegisterFamily::AddressLatch, 512, 512, 0, 0},
        {86, "Jaleco JF-13", "jaleco86", RegisterFamily::LowLatch, 128, 128, 64, 64},
        {140, "Jaleco JF-11/14", "jaleco140", RegisterFamily::LowLatch, 128, 128, 32, 128},
        {200, "NROM-128 multicart", "multicart200", RegisterFamily::AddressLatch, 32, 128, 16, 64},
        {202, "150-in-1 multicart", "multicart202", RegisterFamily::AddressLatch, 128, 128, 64, 64},
        {212, "Super HiK multicart", "multicart212", RegisterFamily::AddressLatch, 32, 128, 16, 64},
        {63, "NTDEC Powerful multicart", "multicart63", RegisterFamily::AddressLatch, 3072, 3072, 0, 0},
        {107, "Magic Dragon", "mapper107", RegisterFamily::Latch, 128, 128, 64, 64},
        {203, "35-in-1", "multicart203", RegisterFamily::Latch, 64, 64, 32, 32},
        {228, "Active Enterprises (Action 52)", "action52", RegisterFamily::CombinedLatch, 256, 1536, 128, 512},
        {229, "31-in-1", "multicart229", RegisterFamily::AddressLatch, 512, 512, 256, 256},
        {45, "GA23C MMC3 multicart", "mmc3-cyclic", RegisterFamily::CyclicMmc3, 256, 1024, 0, 1024},
        {87, "Jaleco J87", "j87", RegisterFamily::LowLatch, 16, 32, 16, 32},
        {155, "MMC1A", "mmc1a", RegisterFamily::Mmc1, 128, 128, 128, 128},
        {105, "Nintendo NES-EVENT (NWC 1990)", "nwc105", RegisterFamily::Mmc1, 256, 256, 0, 0},
        {184, "Sunsoft-1", "sunsoft1", RegisterFamily::LowLatch, 32, 32, 16, 32},
        {79, "NINA-03 / NINA-06", "nina03", RegisterFamily::LowLatch, 32, 64, 16, 64},
        {113, "HES NTD-8", "nina-extended", RegisterFamily::LowLatch, 64, 256, 64, 128},
        {146, "Sachen 3015 / SA-016", "nina03", RegisterFamily::LowLatch, 32, 64, 16, 64},
        {111, "GTROM (ROM read)", "gtrom", RegisterFamily::LowLatch, 512, 512, 0, 0},
        {174, "NTDEC 5-in1", "multicart174", RegisterFamily::AddressLatch, 128, 128, 64, 64},
        {177, "Waixing 32K latch", "mapper177", RegisterFamily::Direct, 512, 1024, 0, 0},
        {240, "C&E / Supertone", "mapper240", RegisterFamily::LowLatch, 128, 128, 128, 128},
        {15, "Contra Function 16", "multicart15", RegisterFamily::Latch, 1024, 1024, 0, 0},
        {77, "Irem Napoleon Senki", "irem77", RegisterFamily::Latch, 128, 128, 32, 32},
        {225, "ET-4310 / K-1010", "multicart225", RegisterFamily::AddressLatch, 256, 2048, 128, 1024},
        {242, "ET-113 dual ROM", "multicart242", RegisterFamily::AddressLatch, 640, 640, 0, 0},
        {255, "110-in-1", "multicart225", RegisterFamily::AddressLatch, 256, 2048, 128, 1024},
        {23, "Konami VRC2b / VRC4e/f", "vrc23", RegisterFamily::Direct, 128, 128, 128, 128},
        {73, "Konami VRC3", "vrc3", RegisterFamily::Direct, 128, 128, 0, 0},
        {80, "Taito X1-005", "x1005", RegisterFamily::LowLatch, 128, 128, 128, 128},
        {82, "Taito X1-017 (legacy layout)", "x1017", RegisterFamily::LowLatch, 128, 128, 128, 256},
        {207, "Taito X1-005 (CHR mirroring)", "x1005", RegisterFamily::LowLatch, 256, 256, 128, 128},
        {67, "Sunsoft 3", "sunsoft3", RegisterFamily::Direct, 128, 128, 128, 128},
        {75, "Konami VRC1", "vrc1", RegisterFamily::Direct, 128, 128, 128, 128},
        {42, "FDS conversion / Mapper 42", "fds42", RegisterFamily::Direct, 128, 128, 0, 128},
        {50, "761214 FDS conversion", "fds50", RegisterFamily::LowLatch, 128, 128, 0, 0},
        {120, "Tobidase Daisakusen conversion", "fds120", RegisterFamily::LowLatch, 96, 96, 0, 0},
        {125, "LH32 / Monty conversion", "lh32", RegisterFamily::LowLatch, 128, 128, 0, 0},
        {189, "TXC MMC3 / 32K PRG latch", "txc189", RegisterFamily::Direct, 128, 256, 128, 256},
        {213, "32K address multicart", "multicart213", RegisterFamily::AddressLatch, 128, 128, 64, 64},
        {221, "NTDEC 400-in-1", "multicart221", RegisterFamily::AddressLatch, 512, 512, 0, 0},
        {288, "GK CX-1", "multicart288", RegisterFamily::AddressLatch, 128, 128, 64, 64},
        {36, "TXC 01-22000-400 (ASIC)", "txc36", RegisterFamily::LowLatch, 64, 128, 64, 128},
        {185, "CNROM with CHR protection", "cnrom185", RegisterFamily::Direct, 16, 32, 8, 8},
        {399, "Star Versus (rewired CPLD)", "starversus", RegisterFamily::Direct, 128, 128, 0, 0},
        {91, "J.Y. YY830624C/JY830848C", "jy91", RegisterFamily::LowLatch, 128, 128, 32, 512},
        {104, "Pegasus Golden Five", "pegasus104", RegisterFamily::Direct, 1280, 1280, 0, 0},
        {122, "J.Y. Mahjong (dual CHR latch)", "jy122", RegisterFamily::Direct, 32, 32, 32, 32},
        {142, "Kaiser KS7032", "ks7032", RegisterFamily::Direct, 128, 128, 0, 0},
        {272, "VRC/PAL bootleg", "vrc-pal272", RegisterFamily::Direct, 128, 128, 128, 128},
        {380, "970630C multicart", "multicart380", RegisterFamily::AddressLatch, 512, 512, 0, 0},
        {396, "YY850437C multicart", "multicart396", RegisterFamily::Direct, 256, 256, 0, 0},
        {55, "Mario1 Malee 2 (fixed ROM)", "malee2", RegisterFamily::Direct, 48, 48, 8, 8},
        {236, "Realtec 8031/8155/8099/8106", "realtec236", RegisterFamily::AddressLatch, 128, 512, 0, 128},
        {290, "Asder NTD-03", "ntd03", RegisterFamily::AddressLatch, 128, 512, 64, 256},
        {41, "Caltron 6-in-1", "caltron41", RegisterFamily::LowLatch, 256, 256, 128, 128},
        {162, "Waixing FS304 (ROM read)", "fs304", RegisterFamily::LowLatch, 1024, 2048, 0, 0},
        {163, "Nanjing (ROM read)", "nanjing163", RegisterFamily::LowLatch, 1024, 2048, 0, 0},
        {97, "Irem TAM-S1", "tam-s1", RegisterFamily::Direct, 256, 256, 0, 0},
        {178, "Waixing FS305", "fs305", RegisterFamily::LowLatch, 512, 1024, 0, 0},
        {227, "810449-C-A1 multicart", "multicart227", RegisterFamily::AddressLatch, 512, 1024, 0, 0},
        {40, "NTDEC 2722 FDS conversion", "fds40", RegisterFamily::Direct, 64, 64, 8, 8},
        {46, "Color Dreams multicart", "colordreams46", RegisterFamily::LowLatch, 128, 1024, 64, 1024},
        {93, "Sunsoft-2 / Sunsoft-3R", "sunsoft93", RegisterFamily::Latch, 128, 128, 0, 0},
        {144, "Color Dreams OR bit 0", "colordreams144", RegisterFamily::Latch, 32, 128, 8, 128},
        {114, "SuperGame scrambled MMC3", "mmc3-114", RegisterFamily::LowLatch, 128, 256, 128, 256},
        {182, "Hosenkan scrambled MMC3", "mmc3-182", RegisterFamily::LowLatch, 128, 256, 128, 256},
        {286, "Waixing BS-5", "bs5", RegisterFamily::AddressLatch, 128, 128, 64, 64},
        {62, "Super 700-in-1", "multicart62", RegisterFamily::CombinedLatch, 512, 2048, 256, 1024},
        {519, "EH8813A multicart", "eh8813a", RegisterFamily::CombinedLatch, 64, 128, 32, 128},
        {72, "Jaleco JF-17", "jf17", RegisterFamily::Latch, 128, 128, 128, 128},
        {92, "Jaleco JF-19", "jf19", RegisterFamily::Latch, 256, 256, 128, 128},
        {232, "Camerica BF9096 (Quattro)", "bf9096", RegisterFamily::Latch, 256, 256, 0, 0},
        {312, "Kaiser KS7013B", "ks7013b", RegisterFamily::LowLatch, 128, 128, 0, 0},
        {552, "Taito X1-017 (physical ROM order)", "x1017-physical", RegisterFamily::LowLatch, 128, 128, 128, 256},
        {261, "NTDEC 810544-C-A1", "ntdec261", RegisterFamily::AddressLatch, 256, 256, 128, 128},
        {319, "HP-898F / KD-7/9-E", "hp898f", RegisterFamily::LowLatch, 128, 128, 64, 64},
        {470, "INX-007T-V01 (ROM read)", "aorom-outer470", RegisterFamily::LowLatch, 1024, 1024, 0, 0},
        {34, "BNROM (ROM read)", "bnrom34", RegisterFamily::Latch, 64, 128, 0, 0},
        {39, "Study and Game multicart", "multicart39", RegisterFamily::Latch, 1024, 1024, 0, 0},
        {96, "Oeka Kids", "oekakids96", RegisterFamily::Latch, 128, 128, 0, 0},
        {176, "FK23C MMC3", "fk23c", RegisterFamily::OuterMmc3, 256, 512, 128, 512},
        {196, "MRCM MMC3 rewired", "mmc3-196", RegisterFamily::OuterMmc3, 128, 128, 128, 256},
        {366, "GN45 MMC3 multicart", "gn45", RegisterFamily::OuterMmc3, 512, 512, 512, 512},
        {56, "Kaiser KS202 / KS7022C", "kaiser202", RegisterFamily::Direct, 256, 256, 128, 128},
        {201, "Novel Diamond multicart", "multicart201", RegisterFamily::AddressLatch, 32, 128, 8, 64},
        {214, "NROM-128 multicart", "multicart214", RegisterFamily::AddressLatch, 16, 64, 8, 32},
        {235, "Golden Game 100-in-1", "goldengame235", RegisterFamily::AddressLatch, 1024, 1024, 0, 0},
        {57, "M2 multicart 57", "pulse57", RegisterFamily::PulseM2, 128, 128, 128, 128},
        {59, "Address strobe multicart", "strobe59", RegisterFamily::PulseM2, 128, 128, 64, 64},
        {226, "Super 42/76-in-1", "pulse226", RegisterFamily::PulseM2, 512, 2048, 0, 0},
        {237, "M2 multicart 237", "pulse237", RegisterFamily::PulseM2, 1024, 1024, 0, 0},
        {289, "M2 multicart 289", "pulse289", RegisterFamily::PulseM2, 512, 2048, 0, 0},
        {314, "M2 multicart 314", "pulse314", RegisterFamily::PulseM2, 1024, 1024, 0, 0},
        {332, "M2 multicart 332", "pulse332", RegisterFamily::PulseM2, 128, 256, 64, 128},
    };
    count = sizeof(profiles) / sizeof(profiles[0]);
    return profiles;
}
const FamilyProfile *family_profile(unsigned mapper)
{
    std::size_t count = 0;
    const FamilyProfile *profiles = family_profiles(count);
    for (std::size_t i = 0; i < count; ++i)
        if (profiles[i].mapper == mapper) return profiles + i;
    return NULL;
}
// Submapper-sensitive register wiring must match the generated Sanni case.
unsigned family_submapper_mask(unsigned mapper)
{
    switch (mapper) {
    case 185: return 0xf0u; // documented CHR-enable values 0..3.
    case 446: return (1u << 2) | (1u << 3); // documented non-battery layouts only.
    case 399: return 1u << 1; // rewired register window only.
    case 396: return 3u; // standard and YY850437C, same bank register decoding.
    case 34: return 1u << 2; // explicit BNROM, not NINA-001.
    case 196: return (1u << 1) | (1u << 2); // physical A1/A2 wiring, normal PRG banking only.
    case 242: return 1u << 1; // ET-113 two-chip board only.
    case 116: return 7u; // Huang-1/2 single-game MMC3 mode, not reset multicart.
    case 16: return (1u << 4) | (1u << 5);
    case 19: return (1u << 2) | (1u << 3) | (1u << 5);
    case 23: return (1u << 1) | (1u << 2) | (1u << 3);
    case 21: case 85: return 1u << 1; // VRC4a and VRC7b wiring only.
    case 25: case 210: return (1u << 1) | (1u << 2);
    case 78: return (1u << 1) | (1u << 3);
    case 30: return 7u; // $C000 bank-select only; battery flag blocked above HAL.
    default: return 1u;
    }
}
const GeometryPair *family_exact_geometries(unsigned mapper, std::size_t &count)
{
    static const GeometryPair reset60[] = {{32, 16}, {64, 32}};
    static const GeometryPair waixing165[] = {{256, 256}, {512, 128}};
    static const GeometryPair mindkids224[] = {{256, 256}, {1024, 0}};
    static const GeometryPair fds43[] = {{80, 8}};
    static const GeometryPair txc36[] = {{64, 64}, {128, 128}};
    static const GeometryPair pegasus[] = {{1280, 0}};
    static const GeometryPair malee[] = {{48, 8}};
    static const GeometryPair realtec[] = {{128, 64}, {256, 128}, {512, 0}};
    static const GeometryPair multi62[] = {{512, 256}, {1024, 512}, {2048, 1024}};
    static const GeometryPair eh8813[] = {{64, 32}, {128, 64}, {128, 128}};
    static const GeometryPair ntdec[] = {{3072, 0}};
    static const GeometryPair fds42[] = {{128, 0}, {128, 128}};
    static const GeometryPair fds120[] = {{96, 0}};
    static const GeometryPair txc189[] = {{128, 128}, {256, 256}};
    static const GeometryPair fk23c[] = {{256, 128}, {512, 512}};
    static const GeometryPair et113[] = {{640, 0}};
    static const GeometryPair et4310[] = {{256, 128}, {512, 256}, {1024, 512}, {2048, 1024}};
    static const GeometryPair active[] = {{256, 128}, {1536, 512}};
    static const GeometryPair pulse332[] = {{128, 64}, {256, 128}};
    static const GeometryPair cyclic45[] = {{256, 0}, {512, 512}, {1024, 1024}};
    switch (mapper) {
    case 60: count = sizeof(reset60) / sizeof(reset60[0]); return reset60;
    case 165: count = sizeof(waixing165) / sizeof(waixing165[0]); return waixing165;
    case 224: count = sizeof(mindkids224) / sizeof(mindkids224[0]); return mindkids224;
    case 43: count = sizeof(fds43) / sizeof(fds43[0]); return fds43;
    case 36: count = sizeof(txc36) / sizeof(txc36[0]); return txc36;
    case 104: count = sizeof(pegasus) / sizeof(pegasus[0]); return pegasus;
    case 55: count = sizeof(malee) / sizeof(malee[0]); return malee;
    case 236: count = sizeof(realtec) / sizeof(realtec[0]); return realtec;
    case 62: count = sizeof(multi62) / sizeof(multi62[0]); return multi62;
    case 519: count = sizeof(eh8813) / sizeof(eh8813[0]); return eh8813;
    case 42: count = sizeof(fds42) / sizeof(fds42[0]); return fds42;
    case 120: count = sizeof(fds120) / sizeof(fds120[0]); return fds120;
    case 189: count = sizeof(txc189) / sizeof(txc189[0]); return txc189;
    case 176: count = sizeof(fk23c) / sizeof(fk23c[0]); return fk23c;
    case 45: count = sizeof(cyclic45) / sizeof(cyclic45[0]); return cyclic45;
    case 63: count = sizeof(ntdec) / sizeof(ntdec[0]); return ntdec;
    case 225: case 255: count = sizeof(et4310) / sizeof(et4310[0]); return et4310;
    case 242: count = sizeof(et113) / sizeof(et113[0]); return et113;
    case 228: count = sizeof(active) / sizeof(active[0]); return active;
    case 332: count = sizeof(pulse332) / sizeof(pulse332[0]); return pulse332;
    default: count = 0; return NULL;
    }
}
bool geometry(unsigned mapper, unsigned submapper, unsigned prg, unsigned chr)
{
    if (mapper == 446u)
        return chr == 0u && ((submapper == 2u && prg == 512u) ||
                            (submapper == 3u && prg == 1024u));
    if (const FamilyProfile *p = family_profile(mapper)) {
        if (submapper >= 16u || !(family_submapper_mask(mapper) & (1u << submapper)))
            return false;
        std::size_t count = 0;
        const GeometryPair *pairs = family_exact_geometries(mapper, count);
        if (count) {
            for (std::size_t i = 0; i < count; ++i)
                if (pairs[i].prg_kib == prg && pairs[i].chr_kib == chr)
                    return true;
            return false;
        }
        return power_two(prg) && (chr == 0u || power_two(chr)) &&
            prg >= p->prg_min && prg <= p->prg_max &&
            chr >= p->chr_min && chr <= p->chr_max;
    }
    // SMD133: retain the original 512 KiB profiles. Later revisions
    // 2-11 use upstream internal cases 995-999, never public IDs.
    // Keep the 8-bit generated inner bank operand in range.
    if (mapper == 268)
        return chr == 0u && ((submapper <= 1u && prg == 512u) ||
            (submapper >= 2u && submapper <= 11u &&
             (prg == 512u || prg == 1024u || prg == 2048u)));
    if (mapper == 1)
        return (submapper == 0 || (submapper == 5 && prg == 32u)) &&
               power_two(prg) && prg >= 32 && prg <= 512 &&
               (chr == 0 || (power_two(chr) && chr >= 8 && chr <= 128));
    // NES 2.0: 0 unspecified, 1 no bus conflicts, 2 AND conflicts
    // for discrete UxROM/CNROM/AxROM. Keep conflict-safe selection for
    // all three because a probe fingerprint alone is not board proof.
    if (mapper == 2 || mapper == 3 || mapper == 7) {
        if (submapper > 2) return false;
    } else if (submapper != 0) return false;
    switch (mapper) {
    case 2: return power_two(prg) && prg >= 64 && prg <= 256 && chr == 0;
    case 3: return (prg == 16 || prg == 32) &&
                   power_two(chr) && chr >= 8 && chr <= 32;
    case 4: return power_two(prg) && prg >= 32 && prg <= 512 &&
                   (chr == 0 || (power_two(chr) && chr >= 8 && chr <= 256));
    case 7: return power_two(prg) && prg >= 64 && prg <= 256 && chr == 0;
    case 11: return power_two(prg) && prg >= 32 && prg <= 128 &&
                    (chr == 0 || (power_two(chr) && chr >= 8 && chr <= 128));
    case 13: return prg == 32 && chr == 0; // CPROM: ROM read only, no CHR-RAM writes.
    case 66: return power_two(prg) && prg >= 32 && prg <= 128 &&
                    power_two(chr) && chr >= 8 && chr <= 32;
    case 71: return power_two(prg) && prg >= 64 && prg <= 256 && chr == 0;
    case 206: return power_two(prg) && prg >= 32 && prg <= 128 &&
                     power_two(chr) && chr >= 16 && chr <= 64;
    default: return false;
    }
}
bool mmc1_lab_enabled()
{
    // Kept for source ABI compatibility; mapper 1 is normal ROM-read support.
    return true;
}
bool mmc1_layout_enabled(unsigned submapper, unsigned prg,
                         unsigned chr, bool battery)
{
    // Battery-backed MMC1 boards require an SRAM-safe M2/ROMSEL write
    // pulse not yet provided by the kernel. No manual override bypass.
    return !battery && geometry(1u, submapper, prg, chr);
}
bool runtime_writes_enabled()
{
    return true;
}

bool runtime_mapper_enabled(unsigned mapper)
{
    // Explicit list: newly ported geometry alone must not enable writes.
    return family_profile(mapper) != NULL || mapper == 1 || mapper == 2 || mapper == 3 ||
           mapper == 4 || mapper == 7 || mapper == 11 || mapper == 13 ||
           mapper == 66 || mapper == 71 || mapper == 206 || mapper == 268;
}

void dump(unsigned mapper, unsigned submapper, unsigned prg_kib,
          unsigned chr_kib, const retrode3_host_io_v1 *io, bool smd_no_prg_ram)
{
    if (!geometry(mapper, submapper, prg_kib, chr_kib) ||
        !(mapper == 1 ? mmc1_layout_enabled(submapper, prg_kib, chr_kib, false)
                       : runtime_mapper_enabled(mapper)))
        throw std::runtime_error("NES mapper layout not approved for register writes");
    check_cancel(io);
    // Preflight all fixed-bank conflict values before the first write.
    uint16_t addresses[32] = {};
    if (mapper == 2 || mapper == 30)
        safe_conflict_addresses(0xc000, prg_kib / 16, addresses, io);
    if (mapper == 3) safe_conflict_addresses(0x8000, chr_kib / 8, addresses, io);
    if (smd_no_prg_ram && (mapper != 268u || submapper != 0u ||
                           prg_kib != 512u || chr_kib != 0u))
        throw std::runtime_error("invalid NES no-PRG-RAM board profile");
    GeneratedContext state = {mapper, submapper, false, smd_no_prg_ram, io, 0, {}, false, 0xffu,
                              prg_kib, chr_kib, false, false, 0u, 0u};
    ContextScope scope(state);
    // Upstream 228 uses exponent 6 for 1024 KiB plus its explicit
    // third-chip loop; 63 emits exactly 192 16-KiB banks.
    // Public geometry and output length remain the actual sizes.
    const unsigned prg_exponent = mapper == 228u && prg_kib == 1536u ?
        6u : exponent(prg_kib, 16);
    const unsigned upstream_mapper = mapper == 268u && submapper >= 2u ?
        (995u + (submapper - 2u) / 2u) : mapper;
    OSCR::Cores::NES::generatedReadPRG(upstream_mapper, prg_exponent);
    if (chr_kib) {
        state.chr_phase = true;
        state.outer_initialized = false;
        state.cyclic_index = 0u;
        state.reset_count = 0u;
        state.register_select = 0xffu;
        OSCR::Cores::NES::generatedReadCHR(mapper, exponent(chr_kib, 4));
    }
}

// Reviewed register addresses and maximum data values for direct ASICs.
// Bank order and values themselves still originate in the generated code.
struct DirectRegisterRule {
    unsigned mapper, address, min_value, max_value;
};
static bool direct_register_allowed(unsigned mapper, unsigned address, unsigned data)
{
    // J.Y. ASIC: upstream selects 8 KiB PRG and CHR windows.
    // These profiles fit inside a single 512 KiB outer bank.
    if (mapper == 35u || mapper == 90u || mapper == 209u || mapper == 211u)
        return (address == 0xd000u && data == 2u) ||
               (address == 0xd003u && data == 0x20u) ||
               ((address == 0x8000u || address == 0x9000u) && data < 64u);
    static const DirectRegisterRule rules[] = {
        {175, 0xa000, 0, 15},
        {331, 0xe000, 0, 3}, {331, 0xa000, 0, 248},
        {168, 0x8000, 0, 192},
        {185, 0x8000, 0, 0}, {399, 0xe001, 0, 7},
        {104, 0x8000, 0, 4}, {104, 0xc000, 0, 15},
        {122, 0x8000, 0, 7},
        {142, 0xe000, 1, 1}, {142, 0xf000, 0, 15},
        {272, 0x8000, 0, 15}, {272, 0x9002, 0, 0}, {272, 0x9004, 0, 0},
        {272, 0xb000, 0, 15}, {272, 0xb001, 0, 7},
        {396, 0xa000, 0, 1}, {396, 0x8000, 0, 7},
        {97, 0x8000, 0, 15},
        {40, 0xffff, 0, 7},
        {42, 0xe000, 0, 11}, {42, 0x8000, 0, 15},
        {67, 0x8800, 0, 63},
        {75, 0x8000, 0, 15}, {75, 0x9000, 0, 0}, {75, 0x9000, 2, 2},
        {23, 0x8000, 0, 15}, {23, 0x9002, 0, 0}, {23, 0x9008, 0, 0},
        {23, 0xb000, 0, 15}, {23, 0xb001, 0, 7},
        {73, 0xf000, 0, 7},
        {56, 0xe000, 1, 1}, {56, 0xf000, 0, 31}, {56, 0xfc00, 0, 127},
        {177, 0x8000, 0, 31},
        {27, 0xa000, 0, 3}, {27, 0xb000, 0, 7}, {27, 0xb001, 0, 0},
        {18, 0x8000, 0, 15}, {18, 0x8001, 0, 15},
        {18, 0x8002, 0, 15}, {18, 0x8003, 0, 15},
        {18, 0xa000, 0, 15}, {18, 0xa001, 0, 15},
        {22, 0x8000, 0, 15}, {22, 0xb000, 0, 15}, {22, 0xb002, 0, 15},
        {24, 0x8000, 0, 15}, {24, 0xb003, 0, 0}, {24, 0xd000, 0, 255},
        {26, 0x8000, 0, 15}, {26, 0xb003, 0, 0}, {26, 0xd000, 0, 127},
        {32, 0x9000, 1, 1}, {32, 0xa000, 0, 31}, {32, 0xb000, 0, 127},
        {33, 0x8000, 0, 31}, {33, 0x8001, 0, 31}, {33, 0x8002, 0, 127},
        {48, 0x8000, 0, 31}, {48, 0x8001, 0, 31}, {48, 0x8002, 0, 127},
        {65, 0x8000, 0, 31}, {65, 0xb000, 0, 255},
        {68, 0xf000, 0, 7}, {68, 0x8000, 0, 127}, {68, 0x9000, 0, 127},
        {68, 0xa000, 0, 127}, {68, 0xb000, 0, 127},
        {112, 0x8000, 0, 0}, {112, 0x8000, 6, 6}, {112, 0xa000, 0, 255},
        {117, 0x8000, 0, 31}, {117, 0xa000, 0, 255},
        {21, 0xa000, 0, 31}, {21, 0xb000, 0, 15}, {21, 0xb002, 0, 7},
        {25, 0x9005, 0, 0}, {25, 0x8000, 0, 31},
        {25, 0xb000, 0, 15}, {25, 0xb00a, 0, 15},
        {85, 0x8000, 0, 31},
        {85, 0xa000, 0, 255}, {85, 0xa008, 0, 255},
        {85, 0xb000, 0, 255}, {85, 0xb008, 0, 255},
        {85, 0xc000, 0, 255}, {85, 0xc008, 0, 255},
        {85, 0xd000, 0, 255}, {85, 0xd008, 0, 255},
        {210, 0xe000, 0, 31}, {210, 0xe800, 0, 31},
        {210, 0xe800, 0xc0, 0xc0}, {210, 0x8000, 0, 255},
    };
    for (const DirectRegisterRule &r : rules)
        if (mapper == r.mapper && address == r.address &&
            data >= r.min_value && data <= r.max_value)
            return true;
    return false;
}
static bool latch_register_allowed(unsigned mapper, unsigned data)
{
    switch (mapper) {
    case 70: case 152: return (data & ~0x7fu) == 0;
    case 89: return (data & ~0xf7u) == 0;
    case 180: return data < 8u;
    case 93: return (data & ~0x71u) == 0u && (data & 1u);
    case 144: return data < 4u || !(data & 15u);
    case 72: case 92: return (data & ~0xcfu) == 0u && (data & 0xc0u) != 0xc0u;
    case 232: return data <= 3u || (data <= 24u && !(data & 7u));
    case 34: case 96: return data < 4u;
    case 39: return data < 32u;
    case 241: return data < 16u;
    case 30: return data < 32u;
    case 78: return (data & ~0xf7u) == 0;
    case 94: return data <= 28u && !(data & 3u);
    case 148: return data < 8u;
    case 107: return data < 8u;
    case 203: return data <= 12u;
    case 15: return data < 64u && !(data & 1u);
    case 77: return data < 4u || (data <= 0xf0u && !(data & 15u));
    default: return false;
    }
}

// MMC3 outer-bank policies preserve the original bank loops. AVR
// write_prg_byte accepts uint8_t, so the generated Linux loop's absolute
// bank number must be narrowed only after validating the selected window.
static void outer_mmc3_write(GeneratedContext &c, unsigned address, unsigned data)
{
    const unsigned mapper = c.mapper;
    if (address == 0xa001u) {
        if (mapper == 44u) {
            if (data < 0x80u || data > 0x87u) unsupported();
            prg_register(0xa001u, static_cast<uint8_t>(data));
        } else {
            if (data != 0x80u) unsupported();
            // 37/47/49 replace PRG-RAM with a bank latch, and the
            // MMC3 RAM-write-enable output gates that latch.
            if (mapper == 37u || mapper == 47u || mapper == 49u ||
                mapper == 126u || mapper == 422u || mapper == 534u || mapper == 315u || mapper == 52u)
                prg_register(0xa001u, 0x80u);
            // FK23C: disable enhanced WRAM configuration explicitly,
            // leaving the expansion bank registers accessible.
            if (mapper == 176u)
                prg_register(0xa001u, 0u);
            // GN45 uses an independent address-decoded latch. Do not
            // enable MMC3 WRAM or set the board's address-bit-7 lock.
            if (mapper == 366u)
                prg_register(0xa001u, 0u);
        }
        c.outer_initialized = true;
        return;
    }
    if (!c.outer_initialized) unsupported();
    if (address == 0x8000u) {
        if (data != (c.chr_phase ? 2u : 6u)) unsupported();
        c.register_select = data;
        prg_register(0x8000u, static_cast<uint8_t>(data));
        return;
    }
    if (address == 0x8001u) {
        const unsigned banks = c.chr_phase ? c.chr_kib : c.prg_kib / 8u;
        if (c.register_select != (c.chr_phase ? 2u : 6u) || data >= banks)
            unsupported();
        // MRCM wires the MMC3 A0 input to a different CPU pin.
        // Keep the upstream logical selector and bank loop; translate
        // only the data-register address for known physical variants.
        const uint16_t port = mapper == 196u ?
            (c.submapper == 1u ? 0x8002u : 0x8004u) : 0x8001u;
        prg_register(port, static_cast<uint8_t>(data & 0xffu));
        return;
    }
    bool allowed = false;
    switch (mapper) {
    case 52:
        // 256 KiB inner PRG and CHR windows. Never set D7 (lock),
        // nor the smaller-window mode bits D3/D6.
        allowed = address == 0x6000u && (c.chr_phase ?
            (data <= 0x30u && !(data & 15u)) : data < 4u);
        break;
    case 126: case 422: case 534:
        // TEC9719/ING family: only normal MMC3 mode and bounded
        // outer latch; no lock, DIP, CNROM or IRQ controls.
        allowed = (address == 0x6803u && data == 0u) ||
            (address == 0x6800u && (c.chr_phase ?
                (mapper == 126u ? (data == 0u || data == 0x20u) :
                 (data <= 0x18u && !(data & 7u))) : data < 4u));
        // 126 swaps the upper CHR lines and inverts CHR A18.
        // Use physical order rather than the historical dump order.
        if (allowed && address == 0x6800u && c.chr_phase && mapper == 126u)
            data ^= 0x20u;
        break;
    case 315:
        // Stay below the fourth 128 KiB PRG block. The overlap
        // of PRG/CHR bank bits must never select GNROM mode.
        allowed = address == 0x6800u && (c.chr_phase ?
            (data == 0u || data == 2u || data == 8u || data == 10u) :
            (data == 0u || data == 2u));
        break;
    case 12:
        allowed = c.chr_phase && address == 0x4132u && (data == 0u || data == 0x11u);
        break;
    case 37:
        allowed = address == 0x6000u && (data == 0u || data == 3u || data == 4u);
        break;
    case 47:
        // Corrected upstream patch selects the latch by data bit 0.
        allowed = address == 0x6000u && data < 2u;
        break;
    case 49:
        allowed = address == (c.chr_phase ? 0x6800u : 0x6000u) &&
                  (data & ~0xc0u) == 1u;
        break;
    case 115: case 248:
        allowed = (address == 0x6000u && (data == 0u || data == 0x40u)) ||
                  (c.chr_phase && address == 0x6001u && data < 2u);
        break;
    case 116:
        allowed = address == 0x4100u &&
                  (data == 1u || (c.chr_phase && data == 5u));
        break;
    case 134:
        allowed = (address == 0x6000u && (data == 0u || (c.chr_phase && data == 0x20u))) ||
                  (address == 0x6001u &&
                   (c.chr_phase ? (data & ~0x30u) == 0u : data < 4u));
        break;
    case 176:
        // FK23C submapper 0, MMC3 256 KiB PRG mode. The upstream
        // sequence selects only ROM, never extended MMC3 or CNROM.
        allowed = (address == 0x5ff3u && data == 0u) ||
                  (address == 0x5ff0u && data == 1u) ||
                  (!c.chr_phase && address == 0x5ff1u &&
                   (data & ~0x10u) == 0u) ||
                  (c.chr_phase && address == 0x5ff2u &&
                   (data & ~0x20u) == 0u);
        break;
    case 366:
        // GN45 address-latch: A4/A5 select outer block; A7 would
        // switch to WRAM and lock the latch. Only four safe addresses.
        allowed = c.chr_phase ?
            (data < c.chr_kib && address == 0x6800u + ((data & 0x380u) >> 3)) :
            (data < c.prg_kib / 8u && address == 0x6800u + (data & 0x70u));
        allowed = allowed && address <= 0x6830u;
        break;
    case 351:
        allowed = (address == 0x5002u && data == 0u) ||
                  (address == 0x5000u && (data == 0u ||
                     (c.chr_phase && data <= 0xfcu && !(data & 3u)))) ||
                  (address == 0x5001u && data <= 0x7eu && !(data & 1u) &&
                     (!c.chr_phase || data == 0u));
        break;
    default: break;
    }
    if (!allowed) unsupported();
    cpu_mapper_register(address < 0x6000u ? CpuRegisterSpace::Expansion :
                        CpuRegisterSpace::WramOverlay,
                        static_cast<uint16_t>(address), static_cast<uint8_t>(data));
}

// Address-only latches must retain the exact upstream CPU address.
// The data lines are not decoded on these approved board variants.
// Match the ROM byte at that address instead of relocating the write.
static void address_latch_write(GeneratedContext &c, unsigned address, unsigned data)
{
    if (address < 0x8000u || address > 0xffffu) unsupported();
    if (c.mapper != 229u && c.mapper != 225u && c.mapper != 255u &&
        c.mapper != 288u && c.mapper != 261u && c.mapper != 286u && c.mapper != 290u && data != 0u) unsupported();
    bool allowed = false;
    switch (c.mapper) {
    case 380:
        // NROM-128 mode, A8 clear (DIP read redirection disabled).
        allowed = !c.chr_phase && address >= 0xf201u && address <= 0xf27du &&
                  (address & 3u) == 1u;
        break;
    case 236:
        // Realtec: lower latch selects CHR (ROM boards) or upper
        // PRG bits (RAM board). Upper latch in NROM-128 mode only.
        if (c.chr_phase)
            allowed = address >= 0x8000u && address < 0x8000u + c.chr_kib / 8u;
        else if (address >= 0x8000u && address <= 0x8007u)
            allowed = true;
        else if (c.chr_kib)
            allowed = address >= 0xc030u && address < 0xc030u + c.prg_kib / 16u;
        else
            allowed = address >= 0xc030u && address <= 0xc037u;
        break;
    case 290:
        // Exact address-latch encoding; D0-D7 are ignored.
        allowed = c.chr_phase ?
            (data < c.chr_kib / 8u &&
             address == (0x8000u | ((data << 5) & 0x300u) | (data & 7u))) :
            (data < c.prg_kib / 16u &&
             address == (0x8080u | ((data << 10) & 0x7800u) | ((data << 6) & 0x40u)));
        break;
    case 286:
        // BS-5: A4-A7 all set on PRG writes (all DIP enable
        // positions), A0-A3 select the 8 KiB page. CHR uses A0-A4.
        allowed = c.chr_phase ?
            (data < c.chr_kib / 2u && address == 0x8000u + data) :
            (data < c.prg_kib / 8u && address == 0xa0f0u + data);
        break;
    case 261:
        // A9-A7 and A5 select a 16 KiB PRG bank, A6=0
        // selects NROM-128. A3-A0 select 8 KiB CHR.
        allowed = c.chr_phase ?
            (data < c.chr_kib / 8u && address == 0xf000u + data) :
            (data < c.prg_kib / 16u &&
             address == 0xf000u + ((data & 14u) << 6) + ((data & 1u) << 5));
        break;
    case 213:
        // A1/A2 select a 32 KiB PRG bank, A3-A5 select CHR.
        allowed = c.chr_phase ? (address & ~0x38u) == 0x8000u :
                               (address & ~6u) == 0x8000u;
        break;
    case 221:
        // Two address-only latches: outer bank in A5/A6, then
        // inner bank in A0-A2. Only NROM-128 mode is permitted.
        allowed = !c.chr_phase &&
            ((address >= 0x8000u && address <= 0x8060u && !(address & 31u)) ||
             (address >= 0xc000u && address <= 0xc007u));
        break;
    case 288:
        // Data is ignored; preserve the address and mirror the ROM
        // byte, as with other address-only latches.
        allowed = c.chr_phase ?
            (data < c.chr_kib / 8u && address == 0x8000u + data) :
            (data < c.prg_kib / 32u && address == 0x8000u + (data << 3));
        break;
    case 58:
        allowed = c.chr_phase ? (address & ~0x38u) == 0x8000u :
                               (address & ~6u) == 0x8000u;
        break;
    case 61:
        // Only PRG-only boards: Sanni selects NROM-128, with A5
        // choosing A14 and A0-A3 choosing the upper PRG lines.
        allowed = !c.chr_phase && (address & ~0x2fu) == 0x8010u;
        break;
    case 63:
        allowed = !c.chr_phase && address >= 0x8000u && address <= 0x82fcu &&
                  !(address & 3u);
        break;
    case 225: case 255:
        // PRG/CHR high bank is A14, PRG mode is A12. Data is
        // irrelevant on these boards; never access protection RAM.
        if (c.chr_phase)
            allowed = data < c.chr_kib / 8u &&
                address == (0x8000u + ((data & 0x40u) << 8) + (data & 0x3fu));
        else
            allowed = data < c.prg_kib / 16u &&
                address == (0x9000u + ((data & 0x40u) << 8) + ((data & 0x3fu) << 6));
        break;
    case 201:
        allowed = address >= 0x8000u &&
                  address - 0x8000u < (c.chr_phase ? c.chr_kib / 8u : c.prg_kib / 32u);
        break;
    case 214:
        allowed = address >= 0x8000u &&
            (c.chr_phase ? address - 0x8000u < c.chr_kib / 8u :
             !(address & 3u) && ((address - 0x8000u) >> 2) < c.prg_kib / 16u);
        break;
    case 227: {
        // NROM-256: A3-A6 and A8 select a 32 KiB bank.
        const unsigned bank = ((address >> 3) & 15u) | ((address >> 4) & 16u);
        allowed = !c.chr_phase && bank < c.prg_kib / 32u &&
            address == (0x8083u | ((bank & 15u) << 3) | ((bank & 16u) << 4));
        break;
    }
    case 235:
        // Only single-chip 1 MiB version: A8/A9 remain zero.
        // Multi-chip versions need separate chip-select verification.
        allowed = !c.chr_phase && address >= 0x8000u && address <= 0x801fu;
        break;
    case 242:
        // 512-KiB main chip, then 128-KiB replacement chip.
        allowed = !c.chr_phase && !(address & 3u) &&
                  ((address >= 0x8400u && address <= 0x847cu) ||
                   (address >= 0x8000u && address <= 0x801cu));
        break;
    case 174:
        // NTDEC: A4-A6 select 16 KiB PRG, A1-A3 select 8 KiB CHR.
        allowed = c.chr_phase ? (address & ~0x0eu) == 0xff00u :
                               (address & ~0x70u) == 0xff00u;
        break;
    case 229:
        allowed = address >= 0x8000u && address <= 0x801fu &&
                  data == (address & 31u);
        break;
    case 200: case 212:
        allowed = (address & ~7u) == 0x8000u;
        break;
    case 202:
        allowed = (address & ~0x0eu) == 0x8000u;
        break;
    default: break;
    }
    if (!allowed) unsupported();
    uint16_t a = static_cast<uint16_t>(address);
    const uint8_t same = ReadBus().nes_byte(a, NesSpace::Prg);
    prg_register(a, same);
    c.cache_valid = false;
}

// These boards decode a mapper register in CPU expansion or in place
// of WRAM. Only the exact original ROM-bank ports are accepted.
static void low_latch_write(GeneratedContext &c, unsigned address, unsigned data)
{
    // G0151-1: the GAL decodes bank registers separately from SRAM at $6800-$6FFF.
    // Read PRG only via the first 8 KiB window to avoid the vector address override.
    if (c.mapper == 246u) {
        if (c.chr_phase ? (address < 0x6004u || address > 0x6007u ||
                           data >= c.chr_kib / 2u) :
                          (address != 0x6000u || data >= c.prg_kib / 8u))
            unsupported();
        cpu_mapper_register(CpuRegisterSpace::WramOverlay,
                            static_cast<uint16_t>(address), static_cast<uint8_t>(data));
        c.cache_valid = false;
        return;
    }
    // TXC 36 copies its internal accumulator on any PRG write.
    // The pinned routine includes a redundant initial strobe and
    // enables increment mode after copying; neither changes the
    // selected ROM page. Keep the sequence, mirror the ROM byte.
    if (c.mapper == 36u && address >= 0x8000u) {
        if (c.chr_phase ||
            !((address == 0xffffu && data == 0xffu) ||
              (address >= 0xffa0u && address < 0xffa0u + c.prg_kib / 32u &&
               data == ((address - 0xffa0u) << 4)))) unsupported();
        prg_register(static_cast<uint16_t>(address),
                     ReadBus().nes_byte(static_cast<uint16_t>(address), NesSpace::Prg));
        c.cache_valid = false;
        return;
    }
    // J.Y. 91: address-only outer latch. These bounded profiles
    // fit one outer bank in both PRG and CHR; mirror the current
    // ROM byte at the exact address rather than drive arbitrary data.
    if (c.mapper == 91u && address >= 0x8000u) {
        if (address != 0x8000u || data >= (c.chr_phase ? c.chr_kib / 2u : c.prg_kib / 8u))
            unsupported();
        prg_register(0x8000u, ReadBus().nes_byte(0x8000u, NesSpace::Prg));
        c.cache_valid = false;
        return;
    }
    // Caltron inner CHR latch is enabled only with outer A2 set.
    // The pinned loop selects that state explicitly before every pair.
    if (c.mapper == 41u && address >= 0x8000u) {
        if (!c.chr_phase || address != 0xfff0u + data || data >= 4u)
            unsupported();
        prg_register(safe_register_address(0x8000u, static_cast<uint8_t>(data), c.io),
                     static_cast<uint8_t>(data));
        c.cache_valid = false;
        return;
    }
    // Color Dreams 46: outer register in place of WRAM, inner
    // register in PRG window. Retain all original bank operands.
    if (c.mapper == 46u && address == 0x8000u) {
        if (c.chr_phase ? (data > 0x70u || (data & 15u)) : data > 1u)
            unsupported();
        prg_register(safe_register_address(0x8000u, static_cast<uint8_t>(data), c.io),
                     static_cast<uint8_t>(data));
        c.cache_valid = false;
        return;
    }
    // Scrambled MMC3: register index 4 maps to R6, 6 to R2.
    // The documented 114/182 outer CHR register selects 256 KiB,
    // not 128 KiB as the upstream operand assumes. For these
    // single-outer-bank profiles retain outer bank zero throughout.
    if (c.mapper == 114u || c.mapper == 182u) {
        if (address == 0x6000u && !c.chr_phase && data == 0u) {
            // 182 has no outer latch at $6000; it is a WRAM window.
            if (c.mapper == 114u)
                cpu_mapper_register(CpuRegisterSpace::WramOverlay, 0x6000u, 0u);
        } else if (address == 0x6001u && c.chr_phase && data < 2u) {
            if (c.mapper == 114u)
                cpu_mapper_register(CpuRegisterSpace::WramOverlay, 0x6001u, 0u);
        } else if (address == 0xa000u && data == (c.chr_phase ? 6u : 4u)) {
            c.register_select = data;
            prg_register(0xa000u, static_cast<uint8_t>(data));
        } else if (address == 0xc000u && c.register_select == (c.chr_phase ? 6u : 4u) &&
                   data < (c.chr_phase ? c.chr_kib : c.prg_kib / 8u)) {
            prg_register(0xc000u, static_cast<uint8_t>(data));
            c.register_select = 0xffu;
        } else unsupported();
        c.cache_valid = false;
        return;
    }
    // INX-007T-V01: outer bank in expansion space and AOROM
    // inner latch in PRG space. No other data/command writes.
    if (c.mapper == 470u && address == 0x8000u) {
        if (c.chr_phase || data >= 8u) unsupported();
        prg_register(safe_register_address(0x8000u, static_cast<uint8_t>(data), c.io),
                     static_cast<uint8_t>(data));
        c.cache_valid = false;
        return;
    }
    bool allowed = false;
    switch (c.mapper) {
    case 446:
        // Supervisor mode at power-on: select PRG A13..A28.
        // No mapper lock, flash command, or CHR-RAM write enable.
        allowed = !c.chr_phase && ((address == 0x5002u && data == 0u) ||
            (address == 0x5001u && data < c.prg_kib / 8u));
        break;
    case 43:
        // YS-612: bank permutation and fixed upper-window swap only.
        // No IRQ controls at $4122/$8122.
        allowed = !c.chr_phase && ((address == 0x4022u && data < 7u &&
            (data == 1u || !(data & 1u))) || (address == 0x4120u && data < 2u));
        break;
    case 36:
        allowed = c.chr_phase ? (address == 0x4200u && data < c.chr_kib / 8u) :
            ((address == 0x4100u || address == 0x4101u) && data == 0u) ||
            (address == 0x4102u && !(data & 15u) && (data >> 4) < c.prg_kib / 32u) ||
            (address == 0x4103u && (data == 0u || data == 0xffu));
        break;
    case 91:
        // Separate PRG and CHR windows; no IRQ or mirroring writes.
        allowed = c.chr_phase ? (address == 0x6000u && data < c.chr_kib / 2u) :
            (address == 0x7000u && data < c.prg_kib / 8u);
        break;
    case 41:
        // No WRAM on this board. Preserve the address-selected bank
        // and the upstream duplicate strobes.
        allowed = data == 0u && (c.chr_phase ?
            (address >= 0x6004u && address <= 0x601cu && (address & 7u) == 4u) :
            (address >= 0x6000u && address <= 0x6007u));
        break;
    case 162: case 163:
        // Only expansion-space bank controls, never the WRAM window
        // or protection/toggle ports. Original mode initialization.
        allowed = !c.chr_phase && (
            (address == 0x5300u && data == (c.mapper == 162u ? 7u : 4u)) ||
            (address == 0x5200u && data < c.prg_kib / 512u) ||
            (address == 0x5000u && data < 16u));
        break;
    case 178:
        // FS305 NROM-256 mode; only PRG bank selectors. The
        // upstream RAM-bank initialization is unnecessary for ROM reads.
        if (!c.chr_phase && address == 0x4803u && data == 0u) return;
        allowed = !c.chr_phase && ((address == 0x4800u && data == 0u) ||
            (address == 0x4802u && data < c.prg_kib / 128u) ||
            (address == 0x4801u && data < 8u && !(data & 1u)));
        break;
    case 46:
        allowed = address == 0x6000u && (c.chr_phase ?
            (!(data & 15u) && (data >> 1) < c.chr_kib / 8u) :
            data < 16u && data * 2u < c.prg_kib / 32u);
        break;
    case 312:
        // KS7013B decodes a PRG bank latch below $8000.
        allowed = !c.chr_phase && address == 0x6000u && data < c.prg_kib / 16u;
        break;
    case 319:
        // A2 selects the PRG/CHR latch. PRG uses NROM-256
        // (bit 6 set), no unrelated solder-pad or RAM access.
        allowed = c.chr_phase ?
            (address == 0x6000u && !(data & 15u) && (data >> 4) < c.chr_kib / 8u) :
            (address == 0x6004u && data >= 0x40u && data <= 0x58u && !(data & 7u));
        break;
    case 470:
        allowed = !c.chr_phase && address == 0x5000u && data < c.prg_kib / 256u;
        break;
    case 50:
        allowed = !c.chr_phase && address == 0x4022u && data < 16u;
        break;
    case 120:
        allowed = !c.chr_phase && address == 0x41ffu && data < 8u;
        break;
    case 125:
        // LH32 decodes $6000 as a bank latch, not writable PRG RAM.
        // Its volatile RAM is at $C000; do not address it for writes.
        allowed = !c.chr_phase && address == 0x6000u && data < 16u;
        break;
    case 31:
        allowed = !c.chr_phase && address >= 0x5ff8u &&
                  address <= 0x5fffu && data < c.prg_kib / 4u;
        break;
    case 38:
        allowed = address == 0x7000u &&
                  (c.chr_phase ? (data < 16u && !(data & 3u)) : data < 4u);
        break;
    case 86:
        // Do not access the adjacent speech control port at $7000.
        allowed = address == 0x6000u &&
                  (c.chr_phase ? (data & ~0x43u) == 0u :
                                 (data < 0x40u && !(data & 15u)));
        break;
    case 79: case 146:
        allowed = address == 0x4100u &&
                  (c.chr_phase ? data < c.chr_kib / 8u :
                   !(data & 7u) && (data >> 3) < c.prg_kib / 32u);
        break;
    case 113:
        allowed = address == 0x4100u &&
                  (c.chr_phase ? !(data & ~0x47u) &&
                   ((data & 7u) | ((data & 0x40u) >> 3)) < c.chr_kib / 8u :
                   !(data & ~0x38u) && (data >> 3) < c.prg_kib / 32u);
        break;
    case 111:
        // GTROM's flash data/command window is $8000-$FFFF.
        // Only the separate bank latch is written. No reads at $5000
        // either: even a read there may clock the latch on this board.
        allowed = !c.chr_phase && address == 0x5000u && data < 16u;
        break;
    case 240:
        allowed = address == 0x5fffu &&
                  (c.chr_phase ? data < 16u : data < 0x40u && !(data & 15u));
        break;
    case 552:
        // X1-017 physical PRG address order reverses the six register
        // bits; bound the decoded bank, not the numeric register byte.
        // No RAM permission or IRQ registers are touched.
        if (!c.chr_phase) {
            unsigned bank = 0;
            for (unsigned bit = 0; bit < 6u; ++bit)
                bank |= ((data >> bit) & 1u) << (5u - bit);
            allowed = address == 0x7efau && data < 64u && bank < c.prg_kib / 8u;
        } else {
            allowed = (address == 0x7ef6u && data == 0u) ||
                ((address == 0x7ef0u || address == 0x7ef1u) &&
                 !(data & 1u) && data < c.chr_kib);
        }
        break;
    case 80: case 82: case 207:
        // X1-005/X1-017 share the two 2 KiB CHR selectors.
        // Never clock the internal RAM-enable registers $7EF7-$7EF9
        // or IRQ registers. 207 has CHR bit 7 wired to mirroring;
        // the approved 128 KiB CHR geometry never sets that bit.
        if (!c.chr_phase) {
            allowed = address == 0x7efau &&
                (c.mapper == 82u ? !(data & 3u) &&
                   (data >> 2) < c.prg_kib / 8u :
                   data < c.prg_kib / 8u);
        } else {
            allowed = (address == 0x7ef6u && data == 0u) ||
                ((address == 0x7ef0u || address == 0x7ef1u) &&
                 !(data & 1u) && data < c.chr_kib);
        }
        break;
    case 87: case 184:
        allowed = c.chr_phase && address == 0x6000u &&
                  (c.mapper == 87u ? data < 4u : data < c.chr_kib / 4u);
        break;
    case 140:
        allowed = address == 0x6000u &&
                  (c.chr_phase ? data < c.chr_kib / 8u :
                                 (data < 0x40u && !(data & 15u)));
        break;
    default: break;
    }
    if (!allowed) unsupported();
    cpu_mapper_register(address < 0x6000u ? CpuRegisterSpace::Expansion :
                        CpuRegisterSpace::WramOverlay,
                        static_cast<uint16_t>(address), static_cast<uint8_t>(data));
    c.cache_valid = false;
}

// GA23C has four sequential registers at $6000. The documented $6001
// reset strobe initializes the pointer and clears the lock, so repeated
// dumps need not rely on an unknown previous mapper state. Keep Sanni's
// original four writes per block and separate PRG/CHR bank algorithms.
static void cyclic_mmc3_write(GeneratedContext &c, unsigned address, unsigned data)
{
    if (address == 0xa001u && c.chr_phase && data == 0x80u) {
        prg_register(0xa001u, 0x80u);
        return;
    }
    if (!c.outer_initialized) {
        if (address != 0x6000u || data != 0u) unsupported();
        cpu_mapper_register(CpuRegisterSpace::WramOverlay, 0x6001u, 0u);
        c.outer_initialized = true;
        c.cyclic_index = 0u;
    }
    if (address == 0x6000u) {
        const unsigned n = c.cyclic_index & 3u;
        bool valid = false;
        switch (n) {
        case 0: valid = data == 0u; c.register_select = 0xffu; break;
        case 1: valid = c.chr_phase ? data == 0u : !(data & ~0xc0u); break;
        case 2: valid = c.chr_phase ? ((data & 0x0fu) == 0x0fu && data <= 0x3fu) :
                                      !(data & ~0xc0u); break;
        case 3: valid = data == 0x80u; break; // never set the lock bit
        }
        if (!valid) unsupported();
        cpu_mapper_register(CpuRegisterSpace::WramOverlay, 0x6000u,
                            static_cast<uint8_t>(data));
        ++c.cyclic_index;
        return;
    }
    if (!c.cyclic_index || (c.cyclic_index & 3u)) unsupported();
    if (address == 0x8000u) {
        if (c.chr_phase ? data != 2u : (data != 6u && data != 7u))
            unsupported();
        c.register_select = data;
    } else if (address == 0x8001u) {
        if (c.register_select == 0xffu ||
            data >= (c.chr_phase ? c.chr_kib : c.prg_kib / 8u))
            unsupported();
    } else unsupported();
    prg_register(static_cast<uint16_t>(address), static_cast<uint8_t>(data));
}
void generated_write(unsigned address, unsigned data, bool serial)
{
    GeneratedContext &c = context();
    if (address > 0xffffu) unsupported();
    if (c.mapper == 252u || c.mapper == 253u) {
        // VRC4e: CPU A2/A3 select register; A4 is a mirror.
        // No writes to PRG-RAM, IRQ, mirroring or protection ports.
        if (serial) unsupported();
        if (!c.chr_phase) {
            if (address != 0xa010u || data != c.cyclic_index ||
                data >= c.prg_kib / 8u) unsupported();
            ++c.cyclic_index;
        } else {
            const unsigned page = c.cyclic_index;
            if (page >= c.chr_kib) unsupported();
            const unsigned raw = c.mapper == 252u && (page == 6u || page == 7u) ?
                page | 0x80u : page;
            if (address == 0xb000u && data == (raw & 15u) &&
                c.register_select == 0xffu) c.register_select = 0u;
            else if (address == 0xb004u && data == (raw >> 4) &&
                     c.register_select == 0u) {
                c.register_select = 0xffu;
                ++c.cyclic_index;
            } else unsupported();
        }
        prg_register(static_cast<uint16_t>(address), static_cast<uint8_t>(data));
        c.cache_valid = false;
        return;
    }
    // Upstream write_reg_byte is a short register strobe, not necessarily
    // an MMC1 serial bit. Keep full bank data for Sunsoft 3 and the low
    // four VRC1 CHR bits (the high bit is supplied by $9000 upstream).
    // Only non-battery profiles may reach this path. No ordinary-mode
    // fallback on kernels where NES_REG is unavailable.
    if (serial && (c.mapper == 67u || c.mapper == 75u)) {
        if (c.mapper == 67u ?
            (c.chr_phase || address != 0xf800u || data >= 8u) :
            (!c.chr_phase || address != 0xe000u || data >= 32u))
            unsupported();
        uint8_t byte = static_cast<uint8_t>(data & (c.mapper == 75u ? 15u : 255u));
        if (nes_write(static_cast<uint16_t>(address), &byte, 1, NES_MODE_REG) != 1)
            throw std::runtime_error("NES register strobe failed (updated kernel required)");
        c.cache_valid = false;
        return;
    }
    // KT-008 (Mindkids) decodes the extra registers at $5000 only.
    // The pinned shared routine also writes $6000-$6003 for Coolboy:
    // never emit those writes on the battery-backed KT-008 profile.
    if (c.mapper == 224u) {
        if (serial || data > 255u) unsupported();
        if (address == 0xa001u && data == 0x80u) {
            prg_register(0xa001u, 0u); // keep WRAM disabled
            c.outer_initialized = true;
        } else {
            if (!c.outer_initialized) unsupported();
            if (address >= 0x5000u && address <= 0x5003u) {
                const unsigned reg = address & 3u;
                if (c.chr_phase ? (reg != 0u || (data != 0u && data != 8u)) :
                    (reg == 0u ? data >= 8u : reg == 1u ? data != 0x60u : data != 0u))
                    unsupported();
                cpu_mapper_register(CpuRegisterSpace::Expansion,
                                    static_cast<uint16_t>(address), static_cast<uint8_t>(data));
            } else if (address >= 0x6000u && address <= 0x6003u) {
                return; // physical WRAM window, not a mapper register
            } else if (address == 0x8000u && data == (c.chr_phase ? 2u : 6u)) {
                c.register_select = data;
                prg_register(0x8000u, static_cast<uint8_t>(data));
            } else if (address == 0x8001u && c.register_select == (c.chr_phase ? 2u : 6u) &&
                       data < (c.chr_phase ? c.chr_kib : c.prg_kib / 8u)) {
                prg_register(0x8001u, static_cast<uint8_t>(data));
                c.register_select = 0xffu;
            } else unsupported();
        }
        c.cache_valid = false;
        return;
    }
    // TXC 189 has a separate 32 KiB PRG latch and ordinary MMC3
    // CHR registers. Do not enable RAM merely because the shared
    // upstream CHR switch starts with an A001=80 write.
    if (c.mapper == 189u) {
        if (serial || data > 255u) unsupported();
        if (!c.chr_phase) {
            if (address != 0x4132u || (data & 15u) ||
                (data >> 4) >= c.prg_kib / 32u) unsupported();
            cpu_mapper_register(CpuRegisterSpace::Expansion,
                                static_cast<uint16_t>(address), static_cast<uint8_t>(data));
        } else {
            if (address == 0xa001u && data == 0x80u) return;
            if (address == 0x8000u && data == 2u) c.register_select = data;
            else if (address != 0x8001u || c.register_select != 2u ||
                     data >= c.chr_kib) unsupported();
            prg_register(static_cast<uint16_t>(address), static_cast<uint8_t>(data));
        }
        c.cache_valid = false;
        return;
    }
    const FamilyProfile *outer = family_profile(c.mapper);
    if (outer && outer->family == RegisterFamily::CyclicMmc3) {
        if (serial) unsupported();
        cyclic_mmc3_write(c, address, data);
        c.cache_valid = false;
        return;
    }
    if (outer && outer->family == RegisterFamily::OuterMmc3) {
        if (serial) unsupported();
        outer_mmc3_write(c, address, data);
        c.cache_valid = false;
        return;
    }
    if (c.mapper == 105u) {
        // Only the reviewed non-battery NES-EVENT layout. The generated
        // sequence resets the shift latch, unlocks chip selection, then
        // keeps the tournament timer reset while reading both ROMs.
        if (c.chr_phase || data > 0x80u ||
            (address != 0x8000u && address != 0xa000u && address != 0xe000u) ||
            serial != (address == 0xe000u) ||
            (data >= 0x80u && address != 0x8000u)) unsupported();
        mmc1_register(static_cast<uint16_t>(address),
                      static_cast<uint8_t>(data == 0x80u ? 0x80u : data & 1u));
    } else if (c.mapper == 1 || c.mapper == 155) {
        // Original MMC1 serial helper passes the shifted byte; the NES
        // serial input consumes bit 0. Keep the existing no-SRAM pulse mode.
        if (serial && address != 0xe000u) unsupported();
        if (!serial && address == 0xe000u) unsupported();
        mmc1_register(static_cast<uint16_t>(address),
                      static_cast<uint8_t>(data == 0x80u && address == 0x8000u ?
                                           0x80u : data & 1u));
    } else {
        if (serial || data > 255u) unsupported();
        if (c.mapper == 268) {
            if (c.submapper >= 2u) {
                // Later ASICs: keep the original logical bank sequence,
                // but map the duplicate upstream 5xxx/6xxx writes to
                // exactly one physical register window. Never enable RAM.
                const unsigned bank = c.cyclic_index;
                if (c.chr_phase || c.submapper > 11u || bank >= c.prg_kib / 8u)
                    unsupported();
                if (address == 0xa001u && data == 0x80u &&
                    bank == 0u && !c.smd_initialized) {
                    prg_register(0xa001u, 0u);
                    c.smd_initialized = true;
                } else if (c.smd_initialized &&
                           ((address >= 0x5000u && address <= 0x5003u) ||
                            (address >= 0x6000u && address <= 0x6003u))) {
                    const unsigned reg = address & 3u;
                    unsigned r0 = (bank & 0x70u) >> 4;
                    if (c.submapper <= 3u)
                        r0 |= (bank & 0xc00u) >> 6;
                    else if (c.submapper <= 5u)
                        r0 |= (bank & 0x180u) >> 3;
                    else if (c.submapper <= 7u)
                        r0 |= 0x80u | (bank >= c.prg_kib / 16u ? 8u : 0u);
                    // 8/9: no extra-latch clock or CHR-RAM protection.
                    // 10/11: no mirroring-mode changes required for ROM.
                    const unsigned r1 = c.submapper <= 3u ?
                        ((bank & 0x80u) >> 4) | ((bank & 0x100u) >> 6) |
                        ((bank & 0x200u) >> 8) | 0x60u : 0x60u;
                    const unsigned expected = reg == 0u ? r0 : reg == 1u ? r1 : 0u;
                    if (data != expected) unsupported();
                    if (address < 0x6000u) {
                        const unsigned window = (c.submapper & 1u) ? 0x5000u :
                            (c.submapper == 2u ? 0x7000u : 0x6000u);
                        cpu_mapper_register(window < 0x6000u ? CpuRegisterSpace::Expansion :
                            CpuRegisterSpace::WramOverlay,
                            static_cast<uint16_t>(window + reg), static_cast<uint8_t>(data));
                    }
                } else if (c.smd_initialized && address == 0x8000u && data == 6u) {
                    c.register_select = data;
                    prg_register(0x8000u, 6u);
                } else if (c.smd_initialized && address == 0x8001u &&
                           c.register_select == 6u && data == bank) {
                    prg_register(0x8001u, static_cast<uint8_t>(data));
                    c.register_select = 0xffu;
                    ++c.cyclic_index;
                } else unsupported();
                c.cache_valid = false;
                return;
            }
            // On the specifically identified board without PRG-RAM,
            // preserve the upstream A001 and both outer register windows.
            // Other profiles keep WRAM disabled and only use their
            // selected window. All bank values remain tightly bounded.
            if (address == 0xa001u && data == 0x80u) {
                prg_register(0xa001u, c.smd_no_prg_ram ? 0x80u : 0u);
                c.smd_initialized = true;
            } else if ((address >= 0x5000u && address <= 0x5003u) ||
                       (address >= 0x6000u && address <= 0x6003u)) {
                if (!c.smd_initialized) unsupported();
                const unsigned reg = address & 3u;
                if ((reg == 0u && data > 3u) ||
                    (reg == 1u && data != 0x60u) ||
                    (reg >= 2u && data != 0u)) unsupported();
                const unsigned window = c.submapper == 0u ? 0x6000u : 0x5000u;
                if (c.smd_no_prg_ram || (address & 0xf000u) == window)
                    cpu_mapper_register(address >= 0x6000u ? CpuRegisterSpace::WramOverlay :
                        CpuRegisterSpace::Expansion, static_cast<uint16_t>(address),
                        static_cast<uint8_t>(data));
            } else {
                if (!c.smd_initialized ||
                    !((address == 0x8000u && data == 6u) ||
                      (address == 0x8001u && data < 64u))) unsupported();
                prg_register(static_cast<uint16_t>(address), static_cast<uint8_t>(data));
            }
            c.cache_valid = false;
            return;
        }
        if (const FamilyProfile *profile = family_profile(c.mapper)) {
            // Reviewed register families. No expansion/WRAM writes,
            // SRAM enable, PPU writes or unrelated command registers.
            switch (profile->family) {
            case RegisterFamily::Mmc2:
                if ((address != 0xa000u && address != 0xb000u && address != 0xc000u) ||
                    data >= (address == 0xa000u ? 16u : 32u)) unsupported();
                break;
            case RegisterFamily::CyclicMmc3: case RegisterFamily::Mmc1:
            case RegisterFamily::PulseM2: unsupported(); break; // separate primitive
            case RegisterFamily::Reset:
                // 60 is reset-only, never write its PRG window.
                // 233 selects 32 KiB within the current chip. No
                // mirroring/16-KiB-mode bits and no low CPU writes.
                if (c.mapper != 233u || c.chr_phase || address != 0x8000u ||
                    data >= 32u || (data & 1u)) unsupported();
                address = safe_register_address(0x8000u, static_cast<uint8_t>(data), c.io);
                break;
            case RegisterFamily::CombinedLatch:
                // 62: both address and data select CHR; A14 and A6
                // select the extended PRG bank, A5 stays in 32K mode.
                if (c.mapper == 62u) {
                    if (c.chr_phase) {
                        if (address < 0x8000u || address > 0x801fu || data > 3u ||
                            ((address & 31u) * 4u + data >= c.chr_kib / 8u))
                            unsupported();
                    } else {
                        const unsigned bank = ((address & 0x3e00u) >> 9) |
                                              ((address & 0x40u) >> 1);
                        if (data || bank >= c.prg_kib / 32u ||
                            address != 0x8000u + bank * 512u + ((bank & 32u) << 1))
                            unsupported();
                    }
                    break;
                }
                // EH8813A: A1/A2 select a 32K PRG bank, D0-D3
                // select CHR. Keep DIP read redirection (A6) off.
                if (c.mapper == 519u) {
                    if (c.chr_phase ? (address != 0x8000u || data >= c.chr_kib / 8u) :
                        (data || address < 0x8000u || address > 0x8006u ||
                         (address & 1u) || (address & 7u) / 2u >= c.prg_kib / 32u))
                        unsupported();
                    break;
                }
                // 228: A11/A12 select physical PRG chip, A6-A10 select
                // PRG page, A0-A3 and D0-D1 select CHR. Preserve both
                // parts of the upstream write. Never select absent chip 2.
                if (c.mapper != 228u) unsupported();
                if (c.chr_phase) {
                    if (address < 0x8000u || address > 0x800fu || data > 3u ||
                        ((address & 15u) * 4u + data >= c.chr_kib / 8u))
                        unsupported();
                } else {
                    if (data || (address & 0x7fu) || address < 0x8000u ||
                        (c.prg_kib == 256u ? address > 0x8380u :
                         !((address <= 0x8f80u) ||
                           (address >= 0x9800u && address <= 0x9f80u))))
                        unsupported();
                }
                break;
            case RegisterFamily::AddressLatch:
                address_latch_write(c, address, data);
                return;
            case RegisterFamily::LowLatch:
                low_latch_write(c, address, data);
                return;
            case RegisterFamily::OuterMmc3: unsupported(); break; // handled above
            case RegisterFamily::Mmc3:
                if (c.mapper == 195u) {
                    // FS303's GAL decodes a PPU write to CHR bank CA as
                    // ROM-only mode. The write data is irrelevant to the
                    // GAL: mirror the current ROM byte to avoid contention.
                    // Only the explicit non-battery 512/256 KiB profile
                    // is approved. No other PPU writes or WRAM accesses.
                    if (address == 0xa001u && data == 0x80u && !c.outer_initialized) {
                        prg_register(0xa001u, 0u);
                        if (c.chr_phase) {
                            prg_register(0x8000u, 2u);
                            prg_register(0x8001u, 0xcau);
                            check_cancel(c.io);
                            uint8_t byte = ReadBus().nes_byte(0x1000u, NesSpace::Chr);
                            if (nes_write(0x1000u, &byte, 1, NES_MODE_CHR) != 1)
                                throw std::runtime_error("NES FS303 CHR overlay disable failed");
                        }
                        c.outer_initialized = true;
                        c.register_select = 0xffu;
                        c.cache_valid = false;
                        return;
                    }
                    if (!c.outer_initialized) unsupported();
                    if (address == 0x8000u && data == (c.chr_phase ? 2u : 6u))
                        c.register_select = data;
                    else if (address == 0x8001u &&
                             c.register_select == (c.chr_phase ? 2u : 6u) &&
                             data < (c.chr_phase ? c.chr_kib : c.prg_kib / 8u))
                        c.register_select = 0xffu;
                    else unsupported();
                    break;
                }
                if (c.mapper == 165u) {
                    // Both FD/FE selectors must point to the same 4 KiB
                    // ROM page while streaming across the latch addresses.
                    // Selector zero means RAM, selector one aliases ROM page zero.
                    if (!c.chr_phase && address == 0xa001u && data == 0x80u) {
                        prg_register(0xa001u, 0u);
                        c.cache_valid = false;
                        return;
                    }
                    if (address == 0x8000u &&
                        (c.chr_phase ? (data == 2u || data == 4u) : data == 6u))
                        c.register_select = data;
                    else if (address == 0x8001u &&
                        (c.chr_phase ?
                            ((c.register_select == 2u || c.register_select == 4u) &&
                             (data == 1u || (data && !(data & 3u) && data < c.chr_kib))) :
                            (c.register_select == 6u && data < c.prg_kib / 8u))) {
                        c.register_select = 0xffu;
                    } else unsupported();
                    break;
                }
                if (c.mapper == 245u) {
                    // A12 is grounded; use both 2 KiB CHR selectors
                    // so the PRG A19 output does not depend on PPU A11.
                    // Keep the RAM enable and all RAM addresses untouched.
                    if (c.chr_phase) unsupported();
                    if (address == 0xa001u && data == 0x80u) return;
                    if (address == 0x8000u && (data == 0u || data == 6u)) {
                        c.register_select = data;
                    } else if (address == 0x8001u && c.register_select == 0u &&
                               (data == 0u || (data == 0xffu && c.prg_kib == 1024u))) {
                        const uint8_t outer_bit = data ? 2u : 0u;
                        prg_register(0x8001u, outer_bit);
                        prg_register(0x8000u, 1u);
                        prg_register(0x8001u, outer_bit);
                        c.register_select = 0xffu;
                        c.cache_valid = false;
                        return;
                    } else if (address == 0x8001u && c.register_select == 6u &&
                               data < c.prg_kib / 8u) {
                        data &= 63u;
                    } else unsupported();
                    break;
                }
                if (address == 0xa001u && data == 0x80u) return;
                if (address == 0x8000u) {
                    if (data != 0u && data != 2u && data != 3u && data != 6u)
                        unsupported();
                    c.register_select = data;
                } else if (address == 0x8001u) {
                    if (c.register_select == 0xffu ||
                        (c.mapper == 119u && c.register_select != 6u && data >= 64u))
                        unsupported();
                } else unsupported();
                break;
            case RegisterFamily::Direct:
                if (!direct_register_allowed(c.mapper, address, data)) unsupported();
                if ((c.mapper == 40u || c.mapper == 97u || c.mapper == 142u ||
                     c.mapper == 396u) && c.chr_phase) unsupported();
                if (c.mapper == 168u && (c.chr_phase || (data & 63u)))
                    unsupported(); // only PRG bank bits, never the protection/IRQ port
                if (c.mapper == 35u && ((address == 0x8000u && c.chr_phase) ||
                    (address == 0x9000u && (!c.chr_phase || data >= c.chr_kib / 8u))))
                    unsupported();
                if (c.mapper == 399u && (c.chr_phase || c.submapper != 1u))
                    unsupported();
                if (c.mapper == 185u) {
                    if (!c.chr_phase || c.submapper < 4u || c.submapper > 7u)
                        unsupported();
                    // Only D0/D1 select CHR enable. Match the entire ROM
                    // byte, even when the exact two-bit value is absent.
                    ReadBus bus;
                    uint8_t bytes[512];
                    for (unsigned base = 0x8000u; base < 0x10000u; base += sizeof(bytes)) {
                        check_cancel(c.io);
                        bus.nes_block(static_cast<uint16_t>(base), bytes, sizeof(bytes), NesSpace::Prg);
                        for (unsigned j = 0; j < sizeof(bytes); ++j) {
                            if ((bytes[j] & 3u) != c.submapper - 4u) continue;
                            prg_register(static_cast<uint16_t>(base + j), bytes[j]);
                            c.cache_valid = false;
                            return;
                        }
                    }
                    throw std::runtime_error("NES CNROM CHR-enable conflict-safe byte not found");
                }
                if (c.mapper == 104u) {
                    if (c.chr_phase) unsupported();
                    // Preserve outer/inner decode; never set the outer-lock bit.
                    address = safe_register_address(0x8000u, static_cast<uint8_t>(data),
                        c.io, 0x4000u, address & 0x4000u);
                }
                if (c.mapper == 122u) {
                    if (!c.chr_phase) unsupported();
                    // A0 selects the lower/upper CHR register. Preserve A0=0.
                    address = safe_register_address(0x8000u, static_cast<uint8_t>(data), c.io, 1u, 0u);
                }
                if (c.mapper == 142u) {
                    if (address == 0xe000u) c.register_select = data;
                    else if (c.register_select != 1u) unsupported();
                }
                if (c.mapper == 272u) {
                    // This VRC/PAL board has no PRG swap mode. The two
                    // original initialization writes only affect mirroring.
                    if (address == 0x9002u || address == 0x9004u) {
                        if (c.chr_phase) unsupported();
                        return;
                    }
                    if (address == 0xb000u || address == 0xb001u) {
                        if (!c.chr_phase) unsupported();
                    } else if (c.chr_phase && data != 15u) unsupported();
                }
                if (c.mapper == 331u) {
                    // Select 16 KiB PRG mode only. CHR uses D3-D7 of A000;
                    // the outer two bits are independent of the inner latch.
                    if (address == 0xe000u) {
                        if (data >= (c.chr_phase ? c.chr_kib / 128u : c.prg_kib / 128u))
                            unsupported();
                    } else if (c.chr_phase ? (data & 7u) != 0u : data >= 8u)
                        unsupported();
                    address = safe_register_address(0x8000u, static_cast<uint8_t>(data),
                        c.io, 0xe000u, address);
                }
                if (c.mapper == 396u) {
                    // Keep the decoded A13-A15 register window if the
                    // discrete board drives the ROM during writes.
                    address = safe_register_address(0x8000u, static_cast<uint8_t>(data),
                        c.io, 0xe000u, address);
                }
                if (c.mapper == 42u && address != (c.chr_phase ? 0x8000u : 0xe000u))
                    unsupported();
                if (c.mapper == 67u && !c.chr_phase) unsupported();
                if (c.mapper == 75u &&
                    address != (c.chr_phase ? 0x9000u : 0x8000u)) unsupported();
                if (c.mapper == 23u) {
                    // The pinned generated patch expresses a logical high
                    // CHR nibble write at B001. Decode the known physical
                    // submapper instead of guessing it from the ROM date.
                    if (address == 0x9002u || address == 0x9008u) {
                        if (c.chr_phase) unsupported();
                        if (c.submapper == 3u ||
                            address != (c.submapper == 2u ? 0x9008u : 0x9002u))
                            return;
                    } else if (address == 0xb000u || address == 0xb001u) {
                        if (!c.chr_phase) unsupported();
                        if (address == 0xb001u && c.submapper == 2u)
                            address = 0xb004u;
                    } else if (c.chr_phase && (address != 0x8000u || data != 15u))
                        unsupported();
                }
                if (c.mapper == 25u) {
                    // The pinned AVR uses combined aliases B00A/9005
                    // for both VRC4 wirings. NES2 already identifies the
                    // actual PCB; emit only its canonical physical port.
                    if (c.submapper != 1u && c.submapper != 2u) unsupported();
                    if (address == 0x9005u) {
                        if (c.chr_phase) unsupported();
                        address = c.submapper == 1u ? 0x9001u : 0x9004u;
                    } else if (address == 0xb000u || address == 0xb00au) {
                        if (!c.chr_phase) unsupported();
                        if (address == 0xb00au)
                            address = c.submapper == 1u ? 0xb002u : 0xb008u;
                    } else if (c.chr_phase || data >= c.prg_kib / 8u)
                        unsupported();
                }
                if (c.mapper == 210u) {
                    // N175/N340 have ROM-only CHR selectors, unlike N163.
                    // E800 bits 6/7 do not disable CHR-RAM on these ASICs;
                    // suppress that upstream initialization (it would
                    // also change PRG bank 1). Never touch C000 RAM enable.
                    if (c.chr_phase) {
                        if (address == 0xe800u && data == 0xc0u) return;
                        if (address != 0x8000u || data >= c.chr_kib) unsupported();
                    } else if ((address != 0xe000u && address != 0xe800u) ||
                               data >= c.prg_kib / 8u) unsupported();
                }
                if (c.mapper == 73u && c.chr_phase) unsupported();
                if (c.mapper == 56u) {
                    // KS202 select=1 targets CPU $8000-$9FFF; F000 also
                    // clocks the PAL's PRG-A17 bit. FC00 selects 1 KiB
                    // CHR ROM and also clocks the KS202 low PRG nibble.
                    // Never touch IRQ, RAM-select or other registers.
                    if (c.chr_phase ? address != 0xfc00u : address == 0xfc00u)
                        unsupported();
                    if (address == 0xe000u) c.register_select = data;
                    if (address == 0xf000u && c.register_select != 1u)
                        unsupported();
                }
                if (c.mapper == 112u) {
                    if (address == 0x8000u) c.register_select = data;
                    else if (c.register_select == 0xffu ||
                             (c.register_select == 0u && data >= 32u)) unsupported();
                }
                break;
            case RegisterFamily::Mmc5:
                // Sanni's six exact expansion registers. PRG selects ROM
                // (bit 7), not RAM. No RAM-protection, SRAM or ExRAM writes.
                if (!((address == 0x5100u && data == 3u) ||
                      (address == 0x5101u && data == 0u) ||
                      ((address == 0x5114u || address == 0x5115u) &&
                       data >= 0x80u && data < 0xc0u) ||
                      (address == 0x5127u && data < 64u) ||
                      (address == 0x5130u && data < 4u))) unsupported();
                cpu_mapper_register(CpuRegisterSpace::Expansion,
                                    static_cast<uint16_t>(address), static_cast<uint8_t>(data));
                c.cache_valid = false;
                return;
            case RegisterFamily::Bandai:
                if (c.mapper == 153u) {
                    // LZ93D50: all four outer-bank registers must agree.
                    // Never address WRAM, its enable port $800D, or IRQ.
                    if (c.chr_phase ||
                        !((address >= 0x8000u && address <= 0x8003u && data < 2u) ||
                          (address == 0x8008u && data < 16u))) unsupported();
                    break;
                }
                if (c.mapper == 159u) {
                    // LZ93D50 only decodes the upper CPU window.
                    // Drop the generic FCG-1/2 lower-window writes.
                    // EEPROM SCL/SDA ($800D) must never be driven.
                    if (c.chr_phase ?
                        (address != 0x6000u && address != 0x8000u) || data >= c.chr_kib :
                        (address != 0x6008u && address != 0x8008u) || data >= c.prg_kib / 16u)
                        unsupported();
                    if (address < 0x8000u) return;
                    break;
                }
                if (c.mapper == 157u) {
                    if (address != 0x8008u || data >= 16u) unsupported();
                    break;
                }
                // Upstream writes both FCG decode windows. NES2 submapper
                // identifies the real one: avoid writes to the other,
                // particularly the potentially RAM-mapped lower window.
                if ((address != 0x6000u && address != 0x6008u &&
                     address != 0x8000u && address != 0x8008u) ||
                    ((address & 8u) && data >= 16u)) unsupported();
                if (c.submapper == 4u && address < 0x8000u) {
                    cpu_mapper_register(CpuRegisterSpace::WramOverlay,
                                        static_cast<uint16_t>(address), static_cast<uint8_t>(data));
                    c.cache_valid = false;
                    return;
                }
                if ((c.submapper == 4u && address >= 0x8000u) ||
                    (c.submapper == 5u && address < 0x8000u)) return;
                break;
            case RegisterFamily::Namco:
                // Only CHR-ROM selectors here. The distinct upstream
                // write_ram_byte helper is routed separately below.
                if (!c.chr_phase || address < 0x8000u || address > 0xb800u ||
                    (address & 0x7ffu) || data >= c.chr_kib) unsupported();
                break;
            case RegisterFamily::Expansion:
                // Action 53: only the documented register-select and
                // register-data ports, never PRG-RAM or flash commands.
                if (c.mapper != 28u) unsupported();
                if (address == 0x5000u) {
                    if (data != 0u && data != 1u && data != 0x80u && data != 0x81u)
                        unsupported();
                    cpu_mapper_register(CpuRegisterSpace::Expansion, 0x5000u,
                                        static_cast<uint8_t>(data));
                    c.register_select = data;
                    c.cache_valid = false;
                    return;
                }
                if (address != 0x8000u || c.register_select == 0xffu ||
                    (c.register_select == 0x81u ? data >= 32u : data != 0u))
                    unsupported();
                break;
            case RegisterFamily::Latch:
                // Sunsoft-3R only decodes writes in the PRG-ROM
                // window. Suppress upstream access to absent WRAM.
                if (c.mapper == 93u && address == 0x6000u) {
                    if (c.chr_phase || data >= c.prg_kib / 16u) unsupported();
                    return;
                }
                if (c.mapper == 93u && (c.chr_phase || address != 0x8000u ||
                    (data >> 4) >= c.prg_kib / 16u)) unsupported();
                if (c.mapper == 144u && (address < 0xffb0u || address > 0xffbfu ||
                    (c.chr_phase ? ((data & 15u) || (data >> 4) >= c.chr_kib / 8u) :
                     data >= c.prg_kib / 32u))) unsupported();
                // The generator strips the NINA-001 write and delay
                // from the shared BNROM case. Never accept $7FFD here:
                // NINA-001 is not an approved layout.
                if (c.mapper == 34u && c.submapper != 2u) unsupported();
                if (c.mapper == 34u || c.mapper == 39u || c.mapper == 96u) {
                    if (c.chr_phase || address != 0x8000u ||
                        data >= c.prg_kib / 32u) unsupported();
                }
                // These reviewed discrete boards decode the whole PRG
                // write window. Select an equal ROM byte in the current
                // mapping, never a conflicting fallback address.
                if (address < 0x8000u || !latch_register_allowed(c.mapper, data))
                    unsupported();
                if ((c.mapper == 107u && (address != 0xc000u ||
                     (c.chr_phase ? data >= c.chr_kib / 8u :
                      (data & 1u) || data / 2u >= c.prg_kib / 32u))) ||
                    (c.mapper == 203u && (address != 0x8000u ||
                     (c.chr_phase ? data >= c.chr_kib / 8u :
                      (data & 3u) || data / 4u >= c.prg_kib / 16u))))
                    unsupported();
                if (c.mapper == 72u || c.mapper == 92u) {
                    // JF-17/19 latch on rising D7/D6 respectively.
                    // Preserve upstream's assert/deassert pair; never
                    // set both strobes or sound-control bits D4/D5.
                    const unsigned strobe = c.chr_phase ? 0x40u : 0x80u;
                    const unsigned bank = data & 15u;
                    if (address != 0x8000u || (data & 0xc0u & ~strobe) ||
                        bank >= (c.chr_phase ? c.chr_kib / 8u : c.prg_kib / 16u))
                        unsupported();
                    address = safe_register_address(0x8000u, static_cast<uint8_t>(data), c.io);
                } else if (c.mapper == 232u) {
                    // Normal BF9096 wiring only: outer bits D4/D3 in
                    // the lower half, inner D1/D0 in the upper half.
                    // Preserve A14 when finding a conflict-free address.
                    if (c.chr_phase || c.submapper != 0u ||
                        !((address == 0x8000u && data <= 24u && !(data & 7u)) ||
                          (address == 0xc000u && data < 4u))) unsupported();
                    address = safe_register_address(static_cast<uint16_t>(address),
                        static_cast<uint8_t>(data), c.io, 0x4000u, address & 0x4000u);
                } else if (c.mapper == 15u) {
                    // A0/A1 encode the PRG mode. Relocating a conflict
                    // write must not accidentally select another mode.
                    if (c.chr_phase || address != 0x8000u ||
                        data >= c.prg_kib / 16u) unsupported();
                    address = safe_register_address(0x8000u, static_cast<uint8_t>(data),
                                                    c.io, 3u, 0u);
                } else if (c.mapper == 77u) {
                    if (address != 0x8000u ||
                        (c.chr_phase ? ((data & 15u) || data >> 4 >= c.chr_kib / 2u) :
                         data >= c.prg_kib / 32u)) unsupported();
                    address = safe_register_address(0x8000u, static_cast<uint8_t>(data), c.io);
                } else if (c.mapper == 30u || c.mapper == 94u || c.mapper == 107u) {
                    // Mapper 30 can contain flash: ONLY write its bank
                    // latch in $C000-$FFFF, never the flash command area.
                    // Mapper 94 likewise has a fixed upper ROM bank.
                    if (c.mapper == 30u && address < 0xc000u) unsupported();
                    address = safe_register_address(0xc000u, static_cast<uint8_t>(data), c.io);
                } else {
                    address = safe_register_address(0x8000u, static_cast<uint8_t>(data), c.io);
                }
                break;
            case RegisterFamily::Fme7:
                if (address == 0x8000u) {
                    if (data != 0u && data != 8u && data != 9u) unsupported();
                    c.register_select = data;
                } else if (address == 0xa000u) {
                    if ((c.register_select == 8u && data != 0u) ||
                        (c.register_select == 9u && data >= 32u) ||
                        c.register_select == 0xffu) unsupported();
                } else unsupported();
                break;
            }
        } else if (c.mapper == 4 || c.mapper == 206) {
            // MMC3/DxROM register family: never enable writable SRAM.
            if (address == 0xa001u && data == 0x80u) return;
            if (address != 0x8000u && address != 0x8001u) unsupported();
        } else if (c.mapper == 7) {
            if (address != 0x8000u) unsupported();
            address = safe_register_address(0x8000u, static_cast<uint8_t>(data), c.io);
        } else if (c.mapper == 11 || c.mapper == 66 || c.mapper == 71) {
            // Discrete latch boards: the generated upstream code owns all
            // bank values. Restrict its register decode and make each write
            // electrically conflict-safe, even after a PRG bank switch.
            if (c.mapper == 11 && (address < 0xffb0u || address > 0xffbfu || (data & ~0xf3u))) unsupported();
            if (c.mapper == 66 && (address < 0x8000u || (data & ~0x33u))) unsupported();
            if (c.mapper == 71 && (address != 0xc000u || data > 15u)) unsupported();
            address = safe_register_address(c.mapper == 71 ? 0xc000u : 0x8000u,
                                            static_cast<uint8_t>(data), c.io);
        } else if (c.mapper == 2 || c.mapper == 3) {
            if (address < (c.mapper == 2 ? 0xc000u : 0x8000u) ||
                ReadBus().nes_byte(static_cast<uint16_t>(address), NesSpace::Prg) != data)
                throw std::runtime_error("bus-conflict-safe address not found");
        } else unsupported();
        prg_register(static_cast<uint16_t>(address), static_cast<uint8_t>(data));
    }
    c.cache_valid = false;
}

uint8_t generated_read(unsigned address)
{
    GeneratedContext &c = context();
    if (c.mapper == 233u) {
        if (c.chr_phase || address != 0x8001u) unsupported();
        return ReadBus().nes_byte(0x8001u, NesSpace::Prg);
    }
    // Kaiser 175 latches the new PRG bank on a vector read. Do not use
    // the 512-byte conflict-scan cache for this intentional bus event.
    if (c.mapper == 175u) {
        if (c.chr_phase || address != 0xfffcu) unsupported();
        return ReadBus().nes_byte(static_cast<uint16_t>(address), NesSpace::Prg);
    }
    if ((c.mapper != 2 && c.mapper != 3 && c.mapper != 66 &&
         c.mapper != 70 && c.mapper != 152 && c.mapper != 30 &&
         c.mapper != 94 && c.mapper != 148) || address > 0xffffu ||
        address < ((c.mapper == 2 || c.mapper == 30 || c.mapper == 94) ?
                   0xc000u : 0x8000u)) unsupported();
    unsigned base = address & ~511u;
    if (!c.cache_valid || c.cache_base != base) {
        ReadBus().nes_block(static_cast<uint16_t>(base), c.cache, sizeof(c.cache), NesSpace::Prg);
        c.cache_base = base;
        c.cache_valid = true;
    }
    return c.cache[address - base];
}
// Sanni write_ram_byte is a CPU register strobe, not a save write.
// Its M2/ROMSEL sequence matches the kernel legacy NES_PRG cycle at
// E000/E800 in logical order. Physical setup/hold timing is unverified;
// only non-battery Namco 163 layouts are approved by the adapter.
void generated_namco_register(unsigned address, unsigned data)
{
    GeneratedContext &c = context();
    if ((c.mapper != 19u && c.mapper != 532u) ||
        !((!c.chr_phase && address == 0xe000u && data < c.prg_kib / 8u) ||
          (c.chr_phase && address == 0xe800u && data == 0xc0u))) unsupported();
    prg_register(static_cast<uint16_t>(address), static_cast<uint8_t>(data));
    c.cache_valid = false;
}
// All original per-block bank selection loops stay in the generated
// upstream switches. Only the electrical bus primitives are adapted.
void generated_pulse_write(unsigned address, unsigned data)
{
    GeneratedContext &c = context();
    bool allowed = false;
    switch (c.mapper) {
    case 57:
        allowed = address == 0x8800u ?
            (c.chr_phase ? data < 8u : data < 256u && !(data & 31u)) :
            address == 0x8000u && (data == 0x80u || (c.chr_phase && data == 0xc0u));
        break;
    case 226:
        allowed = !c.chr_phase && ((address == 0x8001u && data < 2u) ||
            (address == 0x8000u && !(data & ~0x9eu)));
        break;
    case 237:
        allowed = !c.chr_phase && address == 0x8000u && data >= 0xc0u && data <= 0xdfu;
        break;
    case 289:
        allowed = !c.chr_phase && ((address == 0x6000u && !data) ||
            (address == 0x6001u && data < c.prg_kib / 16u));
        break;
    case 314:
        allowed = !c.chr_phase && ((address == 0x5000u && data == 0x80u) ||
            (address == 0x5001u && data >= 0x80u && data < 0x80u + c.prg_kib / 32u));
        break;
    case 332:
        allowed = c.chr_phase ?
            ((address == 0x6001u && data >= 0x30u && data <= 0x37u) ||
             (address == 0x6000u && (data == 0u || data == 0x40u))) :
            address == 0x6000u && (data & ~0x47u) == 8u;
        // PRG mode includes bit 3, not part of the upper-bank mask.
        if (!c.chr_phase)
            allowed = address == 0x6000u && (data & ~0x47u) == 0x08u;
        break;
    default: break;
    }
    if (!allowed || data > 255u) unsupported();
    uint8_t byte = static_cast<uint8_t>(data);
    if (nes_write(static_cast<uint16_t>(address), &byte, 1, NES_MODE_PRG_PULSE) != 1)
        throw std::runtime_error("NES M2-pulse register write failed (updated kernel required)");
    c.cache_valid = false;
}
void generated_address_strobe(unsigned address)
{
    GeneratedContext &c = context();
    if (c.mapper != 59u || (c.chr_phase ?
        (address < 0x8000u || address > 0x8007u) :
        (address < 0x8000u || address > 0x8060u || (address & 0x1fu))))
        unsupported();
    // Only the address is latched. Preserve matching ROM data at the
    // exact address rather than risk a conflicting arbitrary byte.
    uint16_t a = static_cast<uint16_t>(address);
    uint8_t byte = ReadBus().nes_byte(a, NesSpace::Prg);
    if (nes_write(a, &byte, 1, NES_MODE_ADDR_STROBE) != 1)
        throw std::runtime_error("NES address strobe failed (updated kernel required)");
    c.cache_valid = false;
}
void generated_pulse_block(unsigned address, bool chr)
{
    GeneratedContext &c = context();
    if (chr != c.chr_phase || address > 0xffffu || (address & 511u) ||
        (chr ? (address >= 0x2000u || (c.mapper != 57u && c.mapper != 332u)) :
         (address < 0x8000u || address > 0xfe00u ||
          (c.mapper != 57u && c.mapper != 226u && c.mapper != 289u && c.mapper != 332u))))
        unsupported();
    ReadBus().nes_block(static_cast<uint16_t>(address), OSCR::Storage::Shared::buffer,
                        512, chr ? NesSpace::ChrPulse : NesSpace::PrgPulse);
    OSCR::Storage::Shared::writeBuffer();
    OSCR::UI::ProgressBar::advance(512);
}
void generated_chr_m2_block(unsigned address)
{
    GeneratedContext &c = context();
    if (c.mapper != 45u || !c.chr_phase ||
        (address != 0x1000u && address != 0x1200u) ||
        !c.cyclic_index || (c.cyclic_index & 3u) || c.register_select != 2u)
        unsupported();
    ReadBus().nes_block(static_cast<uint16_t>(address), OSCR::Storage::Shared::buffer,
                        512, NesSpace::ChrM2);
    OSCR::Storage::Shared::writeBuffer();
    OSCR::UI::ProgressBar::advance(512);
}
void generated_waixing_chr_overlay(unsigned page)
{
    GeneratedContext &c = context();
    if (c.mapper != 253u || !c.chr_phase || c.cyclic_index != page ||
        c.register_select != 0xffu ||
        (page != 0u && page != 4u && page != 6u &&
         page != 0x104u && page != 0x106u)) unsupported();
    // C8 moves CHR-RAM to 04/05, 88 moves it to 4C-4F.
    // These command banks are ROM in both documented overlay settings.
    // PPU write data is irrelevant; mirror the read byte to avoid
    // bus contention. No CPU WRAM writes. Fixed-mask boards may ignore
    // the command; adapter then rejects a nonmatching complete CRC.
    const unsigned bank = (page == 4u || page == 0x104u) ? 0x88u : 0xc8u;
    prg_register(0xb000u, static_cast<uint8_t>(bank & 15u));
    prg_register(0xb004u, static_cast<uint8_t>(bank >> 4));
    check_cancel(c.io);
    uint8_t byte = ReadBus().nes_byte(0, NesSpace::Chr);
    if (nes_write(0, &byte, 1, NES_MODE_CHR) != 1)
        throw std::runtime_error("NES Waixing CHR overlay switch failed");
    c.cache_valid = false;
}
void generated_soft_reset()
{
    GeneratedContext &c = context();
    const unsigned limit = c.mapper == 60u ? c.prg_kib / 16u :
        c.mapper == 233u && !c.chr_phase ? 3u : 0u;
    if (c.reset_count >= limit) unsupported();
    if (nes_soft_reset() != 0)
        throw std::runtime_error("NES M2 soft reset failed (updated kernel required)");
    ++c.reset_count;
    c.cache_valid = false;
    check_cancel(c.io);
}
void generated_unsupported() { unsupported(); }
} }

namespace OSCR {
namespace UI {
void printLineSync(const char *) {
    retrode3::nesmapper::generated_unsupported();
}
}
namespace Cores { namespace NES {
void write_prg_byte(unsigned a, unsigned v) { retrode3::nesmapper::generated_write(a,v,false); }
void write_reg_byte(unsigned a, unsigned v) { retrode3::nesmapper::generated_write(a,v,true); }
std::uint8_t read_prg_byte(unsigned a) { return retrode3::nesmapper::generated_read(a); }
std::uint8_t read_chr_byte(unsigned) { retrode3::nesmapper::generated_unsupported(); return 0; }
void write_ram_byte(unsigned a, unsigned v) { retrode3::nesmapper::generated_namco_register(a,v); }
void write_prg_pulsem2(unsigned a, unsigned v) { retrode3::nesmapper::generated_pulse_write(a,v); }
void write_reg_m59(unsigned a) { retrode3::nesmapper::generated_address_strobe(a); }
void dumpPRG_pulsem2(unsigned base, unsigned a) { retrode3::nesmapper::generated_pulse_block(base+a,false); }
void dumpCHR_pulsem2(unsigned a) { retrode3::nesmapper::generated_pulse_block(a,true); }
void dumpCHR_M2(unsigned a) { retrode3::nesmapper::generated_chr_m2_block(a); }
void delay(unsigned) { retrode3::nesmapper::generated_unsupported(); }
void soft_reset() { retrode3::nesmapper::generated_soft_reset(); }
void waixing_chr_overlay(unsigned page) { retrode3::nesmapper::generated_waixing_chr_overlay(page); }
void reset_layout_error() { throw std::runtime_error("NES reset multicart chip signature mismatch"); }
} }
}
