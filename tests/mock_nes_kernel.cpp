// Test-only NES bus emulator. No real GPIO or cartridge writes.
#include "retrode3-lib.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>
#include <vector>

namespace {
unsigned char prg[32768], chr[8192];
unsigned prg_size = 16384, chr_size = 8192;
unsigned mapper = 0, ux_bank = 0, cn_bank = 0, ax_bank = 0;
unsigned reset_bank = 0, reset_calls = 0;
unsigned wx_prg = 0, wx_chr = 0, wx_mask = 0xfe, wx_compare = 0x06;
unsigned mmc_mode = 0, mmc_prg_bank = 0, mmc_chr_bank = 0;
unsigned family_chr[8] = {};
bool mmc2_fe = true;
bool wx165_fe = true, wx165_wram_disabled = false;
bool fs303_overlay = true, fs303_wram_disabled = false;
bool family_pulse(unsigned m)
{
    return m == 57 || m == 59 || m == 226 || m == 237 ||
           m == 289 || m == 314 || m == 332;
}
unsigned pulse_reg = 0, pulse_writes = 0, pulse_high = 0;
bool family_address(unsigned m)
{
    return m == 380 || m == 236 || m == 290 || m == 227 || m == 286 || m == 261 || m == 58 || m == 61 || m == 63 || m == 174 || m == 200 || m == 201 || m == 202 || m == 212 || m == 213 || m == 214 || m == 221 || m == 225 || m == 229 || m == 235 || m == 242 || m == 255 || m == 288;
}
bool family_low(unsigned m)
{
    return m == 246 || m == 446 || m == 43 || m == 36 || m == 91 || m == 41 || m == 162 || m == 163 || m == 178 || m == 46 || m == 114 || m == 182 || m == 312 || m == 552 || m == 319 || m == 470 || m == 31 || m == 38 || m == 79 || m == 86 || m == 87 ||
           m == 50 || m == 80 || m == 82 || m == 111 || m == 113 || m == 120 || m == 125 || m == 140 ||
           m == 146 || m == 184 || m == 189 || m == 207 || m == 240;
}
unsigned nsf_banks[8] = {0, 0, 0, 0, 0, 0, 0, 255};
unsigned ntdec221_outer = 0u, ntdec221_inner = 0u;
unsigned aorom470_outer = 0u;
unsigned quattro_outer = 0u, quattro_inner = 0u;
unsigned jaleco_prev = 0u;
unsigned cd46_outer = 0u, cd46_inner = 0u;
unsigned fs305_outer = 0u, fs305_inner = 0u;
unsigned asic162_outer = 0u, asic162_inner = 0u;
unsigned asic162_mode = 0u;
unsigned realtec_outer = 0u, realtec_inner = 0u;
unsigned multicart396_outer = 0u, multicart396_inner = 0u;
unsigned pegasus_outer = 0u, pegasus_inner = 0u;
unsigned jy91_prg = 0u, jy91_chr = 0u;
unsigned ks175_pending = 0u, ks175_prg = 0u;
unsigned ns331_ctrl = 0u, ns331_regs[2] = {};
unsigned mk224_regs[4] = {}; bool mk224_wram_disabled = false;
unsigned ce246_prg[4] = {63u, 63u, 63u, 63u}, ce246_chr[4] = {};
unsigned fds43_bank = 0u; bool fds43_swap = false;
unsigned smd172_prg = 0u;
unsigned txc36_stage = 0u, txc36_acc = 0u;
bool txc36_invert = false, txc36_increment = false;
unsigned cn185_enable = 0u; bool cn185_selected = false;
unsigned ntd03_prg = 0u; bool ntd03_nrom128 = false;
unsigned scrambled_select = 0xffu, scrambled_chr_outer = 0u;
bool family_outer(unsigned m)
{
    switch (m) {
    case 52: case 126: case 422: case 534: case 315:
    case 12: case 37: case 44: case 45: case 47: case 49: case 115:
    case 116: case 134: case 176: case 196: case 248: case 351: case 366: return true;
    default: return false;
    }
}
unsigned outer_reg[3] = {};
unsigned mmc196_submapper = 1u;
bool fk23c_initialized = false;
bool gn45_ram_disabled = false;
unsigned cyclic_reg[4] = {}, cyclic_pointer = 3u, cyclic_writes = 0u;
unsigned cyclic_prg[2] = {};
bool cyclic_started = false;
bool outer_writable = false;
unsigned outer_prg_bank(unsigned inner)
{
    switch (mapper) {
    case 52: return (inner & 31u) | ((outer_reg[0] & 6u) << 4);
    case 126: case 422: case 534: {
        const unsigned mask = (outer_reg[0] & 0x40u) ? 15u : 31u;
        const unsigned base = ((outer_reg[0] << 4) & 0x70u) |
                              (((outer_reg[0] ^ 0x20u) << 3) & 0x180u);
        return (inner & mask) | (base & ~mask);
    }
    case 315: return ((outer_reg[0] & 6u) << 3) | (inner & 15u);
    case 37: return (inner & ((outer_reg[0] & 4u) ? 15u : 7u)) |
                    ((outer_reg[0] & 4u) ? 16u : (outer_reg[0] == 3u ? 8u : 0u));
    case 44: return outer_reg[0] >= 6u ? 96u | (inner & 31u) :
                    (outer_reg[0] << 4) | (inner & 15u);
    case 47: return (outer_reg[0] << 4) | (inner & 15u);
    case 49: return ((outer_reg[0] >> 6) << 4) | (inner & 15u);
    case 115: case 248: return ((outer_reg[0] & 0x40u) >> 1) | (inner & 31u);
    case 134: return (outer_reg[0] & 0x10u ? 64u : 0u) |
                     ((outer_reg[1] & 2u) << 4) | (inner & 31u);
    case 176: return ((outer_reg[1] << 1) & ~31u) | (inner & 31u);
    case 366: return outer_reg[0] | (inner & 15u);
    case 351: return ((outer_reg[1] & 0xfcu) >> 1) | (inner & 31u);
    default: return inner & 63u;
    }
}
unsigned outer_chr_bank(unsigned inner)
{
    switch (mapper) {
    case 52: return (inner & 255u) | ((((outer_reg[0] >> 4) & 2u) | (outer_reg[0] & 4u)) << 7);
    case 126: case 422: case 534: {
        const unsigned r = outer_reg[0];
        const unsigned mask = (r & 0x80u) ? 127u : 255u;
        const unsigned base = mapper == 126 ?
            ((r << 4) & 0x80u) | (((r ^ 0x20u) << 3) & 0x100u) | ((r << 5) & 0x200u) :
            (((r ^ 0x20u) << 4) & 0x380u) | ((r << 8) & 0x400u);
        return (inner & mask) | (base & ~mask);
    }
    case 315: return (inner & 255u) | ((outer_reg[0] & 1u) << 8) |
                     ((outer_reg[0] & 2u) << 6) | ((outer_reg[0] & 8u) << 3);
    case 12: return ((outer_reg[0] & 1u) << 8) | inner;
    case 37: return ((outer_reg[0] & 4u) << 5) | (inner & 127u);
    case 44: return outer_reg[0] >= 6u ? 768u | inner :
                    (outer_reg[0] << 7) | (inner & 127u);
    case 47: return (outer_reg[0] << 7) | (inner & 127u);
    case 49: return ((outer_reg[0] >> 6) << 7) | (inner & 127u);
    case 115: case 248: return (outer_reg[1] << 8) | inner;
    case 116: return ((outer_reg[0] & 4u) << 6) | inner;
    case 134: return ((outer_reg[0] & 0x20u) << 4) |
                     ((outer_reg[1] & 0x20u) << 3) | inner;
    case 176: return ((outer_reg[2] << 3) & ~255u) | (inner & 255u);
    case 366: return (outer_reg[0] << 3) | (inner & 127u);
    case 351: return ((outer_reg[0] & 0xfcu) << 1) | inner;
    default: return inner;
    }
}
bool family_mmc3(unsigned m)
{
    return m == 195 || m == 165 || m == 224 || m == 245 || m == 64 || m == 76 || m == 88 || m == 95 || m == 118 ||
           m == 119 || m == 154 || m == 158;
}
bool family_direct(unsigned m)
{
    switch (m) {
    case 331: case 175: case 35: case 168: case 185: case 399: case 104: case 122: case 142: case 272: case 396: case 55: case 97: case 40: case 18: case 22: case 24: case 26: case 32: case 33: case 42: case 48:
    case 65: case 67: case 68: case 75: case 112: case 117:
    case 21: case 25: case 85: case 210:
    case 23: case 27: case 56: case 73: case 90: case 177: case 209: case 211: return true;
    default: return false;
    }
}
bool family_latch(unsigned m)
{
    return m == 93 || m == 144 || m == 72 || m == 92 || m == 232 || m == 34 || m == 39 || m == 96 || m == 15 || m == 77 || m == 70 || m == 89 || m == 152 || m == 180 || m == 241 ||
           m == 30 || m == 78 || m == 94 || m == 107 || m == 148 || m == 203;
}
bool family_new(unsigned m)
{
    return family_pulse(m) || family_address(m) || family_low(m) || family_outer(m) || family_mmc3(m) || m == 9 || m == 10 || m == 69 ||
           family_direct(m) || family_latch(m) || m == 28 ||
           m == 5 || m == 16 || m == 19 || m == 60 || m == 233 || m == 252 || m == 253 || m == 532 || m == 105 || m == 155 || m == 153 || m == 159 || m == 157 || m == 228 || m == 62 || m == 519;
}
unsigned direct_prg[2] = {}, direct_chr[8] = {};
unsigned kaiser_selected = 0xffu;
unsigned vrc23_submapper = 1u, vrc25_submapper = 1u;
bool vrc23_swapped = true;
unsigned action53_select = 0xffu;
unsigned bandai153_outer[4] = {};
unsigned bandai_submapper = 4u, mmc5_prg_mode = 3u, mmc5_chr_mode = 0u;
unsigned mmc5_chr_upper = 0u;
bool namco_chr_rom = false;
unsigned smd_window = 0x6000u, smd_outer[4] = {};
unsigned smd_submapper = 0u;
bool smd_wram_enabled = true; // require explicit disabling before outer writes
unsigned smd_seen = 0;
// MMC1 serial registers and 8-KiB CHR banks, mock-only.
unsigned mmc1_shift = 0, mmc1_bits = 0, mmc1_bank = 0;
unsigned mmc1_chr = 0, mmc1_ctrl = 0x0cu;
unsigned nwc_init = 0u;
std::vector<unsigned char> rom_prg, rom_chr;
bool initialized = false;
unsigned char pattern_prg(unsigned i)
{
    return static_cast<unsigned char>((i * 7u + (i >> 8) * 11u +
                                      (i >> 13) * 33u + 13u + (mapper == 63 || mapper == 228 ? (i >> 21) * 79u : 0u)) & 255u);
}
unsigned char pattern_chr(unsigned i)
{
    return static_cast<unsigned char>((i * 5u + (i >> 8) * 17u +
                                      (i >> 10) * 41u + 9u + ((family_outer(mapper) || mapper == 225 || mapper == 255 || mapper == 62 || mapper == 46 || mapper == 246 || mapper == 331 || mapper == 253) ? (i >> 18) * 53u : 0u)) & 255u);
}
void init()
{
    if (initialized) return;
    initialized = true;
    const char *m = std::getenv("RETRODE_MOCK_NES_MAPPER");
    if (m) mapper = static_cast<unsigned>(std::atoi(m));
    mmc2_fe = !std::getenv("RETRODE_MOCK_NES_MMC2_INITIAL_FD");
    if (mapper == 196) {
        const char *sub = std::getenv("RETRODE_MOCK_NES_SUBMAPPER");
        if (sub) mmc196_submapper = static_cast<unsigned>(std::atoi(sub));
    }
    if (mapper == 23) {
        const char *sub = std::getenv("RETRODE_MOCK_NES_SUBMAPPER");
        if (sub) vrc23_submapper = static_cast<unsigned>(std::atoi(sub));
        vrc23_swapped = vrc23_submapper != 3u;
    }
    if (mapper == 25) {
        const char *sub = std::getenv("RETRODE_MOCK_NES_SUBMAPPER");
        if (sub) vrc25_submapper = static_cast<unsigned>(std::atoi(sub));
    }
    if (mapper == 16) {
        const char *sub = std::getenv("RETRODE_MOCK_NES_SUBMAPPER");
        if (sub) bandai_submapper = static_cast<unsigned>(std::atoi(sub));
    }
    if (mapper) {
        prg_size = mapper == 2 ? 65536u :
                   mapper == 3 ? 32768u : 131072u;
        chr_size = mapper == 3 ? 32768u :
                   mapper == 4 ? 65536u : 0u;
        if (mapper == 11 || mapper == 66) { prg_size = 131072u; chr_size = 32768u; }
        if (mapper == 13) { prg_size = 32768u; chr_size = 0u; }
        if (mapper == 71) { prg_size = 131072u; chr_size = 0u; }
        if (mapper == 206) { prg_size = 131072u; chr_size = 65536u; }
        if (mapper == 29) { prg_size = 128u * 1024u; chr_size = 0u; }
        if (mapper == 74) { prg_size = 512u * 1024u; chr_size = 256u * 1024u; }
        if (mapper == 268) {
            prg_size = 512u * 1024u; chr_size = 0u;
            const char *sub = std::getenv("RETRODE_MOCK_NES_SUBMAPPER");
            if (sub) smd_submapper = static_cast<unsigned>(std::atoi(sub));
            if (smd_submapper & 1u) smd_window = 0x5000u;
            else if (smd_submapper == 2u) smd_window = 0x7000u;
        }
        if (mapper == 1 || mapper == 11 || mapper == 13 || mapper == 66 || mapper == 71 || mapper == 206 || mapper == 268 || family_new(mapper)) {
            const char *p = std::getenv("RETRODE_MOCK_NES_PRG_KIB");
            const char *c = std::getenv("RETRODE_MOCK_NES_CHR_KIB");
            if (p) prg_size = static_cast<unsigned>(std::atoi(p)) * 1024u;
            if (c) chr_size = static_cast<unsigned>(std::atoi(c)) * 1024u;
        }
        rom_prg.resize(prg_size);
        rom_chr.resize(chr_size);
        for (unsigned i = 0; i < prg_size; ++i) rom_prg[i] = pattern_prg(i);
        for (unsigned i = 0; i < chr_size; ++i) rom_chr[i] = pattern_chr(i);
        if ((mapper == 29 || mapper == 74) &&
            std::getenv("RETRODE_MOCK_NES_BLOCKED_PROBE")) {
            // Copyright-free zero blocks plus CRC patches for the pinned
            // Glider - Mad House and Robot War IV catalog fingerprints.
            const unsigned char first29[] = {0x55, 0x31, 0x22, 0x59};
            const unsigned char last29[] = {0x82, 0xc9, 0xb1, 0xc8};
            const unsigned char first74[] = {0x7d, 0xc0, 0xe2, 0x53};
            const unsigned char last74[] = {0x16, 0xc3, 0x94, 0x82};
            std::memset(&rom_prg[0], 0, 512);
            std::memset(&rom_prg[prg_size - 8192u], 0, 512);
            std::memcpy(&rom_prg[508], mapper == 29 ? first29 : first74, 4);
            std::memcpy(&rom_prg[prg_size - 8192u + 508],
                        mapper == 29 ? last29 : last74, 4);
        }
        if (mapper == 253) {
            wx_compare = 0x04u;
            if (std::getenv("RETRODE_MOCK_NES_OVERLAY_LATE")) {
                wx_mask = 0xfcu; wx_compare = 0x28u;
            }
        }
        if ((mapper == 252 || mapper == 253) &&
            std::getenv("RETRODE_MOCK_NES_WAIXING_CRC")) {
            const unsigned char fix252[] = {211, 208, 212, 98};
            const unsigned char fix253[] = {159, 109, 57, 147};
            std::memcpy(&rom_chr[chr_size - 4], mapper == 252 ? fix252 : fix253, 4);
        }
        if (mapper == 60 || mapper == 233) {
            const char *initial = std::getenv("RETRODE_MOCK_NES_RESET_START");
            if (initial) reset_bank = static_cast<unsigned>(std::atoi(initial));
        }
        if (mapper == 60 && prg_size == 65536u && chr_size == 32768u &&
            std::getenv("RETRODE_MOCK_NES_RESET_CATALOG_CRC")) {
            // Synthetic test data with catalog payload CRC F07CD6DE.
            const unsigned char fix[] = {0xe1, 0x9a, 0x13, 0x7e};
            std::memcpy(&rom_chr[chr_size - 4], fix, sizeof(fix));
        }
        if (mapper == 233 && prg_size == 1024u * 1024u) {
            rom_prg[1] = 0;
            rom_prg[512u * 1024u + 1u] = 0xef;
            if (std::getenv("RETRODE_MOCK_NES_RESET_BAD_SIGNATURE"))
                rom_prg[512u * 1024u + 1u] = 0xab;
        }
        if (mapper == 1 && prg_size >= 32768u &&
            std::getenv("RETRODE_MOCK_NES_DRMARIO_PROBE")) {
            // 508 zero bytes + CRC32 patch = 0x6607DBDA, the pinned
            // Dr. Mario Europe MMC1 (submapper 5) first-bank fingerprint.
            // Emulates a DB match without bundling a copyrighted ROM.
            std::memset(&rom_prg[0], 0, 508);
            rom_prg[508] = 0x80;
            rom_prg[509] = 0x73;
            rom_prg[510] = 0x12;
            rom_prg[511] = 0x9e;
            if (std::getenv("RETRODE_MOCK_NES_DRMARIO_CRC") &&
                prg_size == 32768u && chr_size == 32768u) {
                // Synthetic ROM payload matched to the pinned complete
                // Dr. Mario Europe CRC32 9735D267 using four changed
                // CHR bytes. This is NOT the Nintendo ROM content.
                rom_chr[chr_size - 4] = 0x03;
                rom_chr[chr_size - 3] = 0x03;
                rom_chr[chr_size - 2] = 0x71;
                rom_chr[chr_size - 1] = 0x00;
            }
        }
        if ((mapper == 1 || mapper == 153 || mapper == 159) && prg_size >= 32768u &&
            std::getenv("RETRODE_MOCK_NES_BATTERY_PROBE")) {
            // The actual Sanni A Ressha de Ikou first-window CRC32
            // A24E2D45, synthesized entirely from zeroes + four bytes.
            std::memset(&rom_prg[0], 0, 508);
            rom_prg[508] = 0x09;
            rom_prg[509] = 0x85;
            rom_prg[510] = 0x01;
            rom_prg[511] = 0x8d;
        }
        if (mapper == 1 && prg_size == 128u * 1024u &&
            chr_size == 0u && std::getenv("RETRODE_MOCK_NES_RAD_RACER_REF")) {
            // A synthetic first 512 bytes with Sanni's Highway Star ID32A.
            // The PAL Rad Racer reference has the same read layout but
            // a DIFFERENT complete PRG CRC. No game data is included.
            std::memset(&rom_prg[0], 0, 508);
            rom_prg[508] = 0xb4; rom_prg[509] = 0x26;
            rom_prg[510] = 0x43; rom_prg[511] = 0x91;
            rom_prg[prg_size - 4] = 0x5f;
            rom_prg[prg_size - 3] = 0x0a;
            rom_prg[prg_size - 2] = 0x3c;
            rom_prg[prg_size - 1] = 0x07;
        }
        if (mapper == 1 && prg_size == 128u * 1024u &&
            chr_size == 32u * 1024u &&
            std::getenv("RETRODE_MOCK_NES_MARIO_YOSHI_EU")) {
            // Synthetic ROM with the EXACT five-times-stable hardware
            // probe pair measured on the PAL NES-SFROM cartridge:
            // 512-byte CRCs at CPU $8000 = 29D1D575, $E000 = 9A78A49D.
            // Final 4 CHR bytes preserve its full payload CRC 836685C4.
            // The reference PRG/CHR game data is NOT included.
            std::memset(&rom_prg[0], 0, 508);
            rom_prg[508] = 0x17; rom_prg[509] = 0xf0;
            rom_prg[510] = 0x59; rom_prg[511] = 0xd8;
            std::memset(&rom_prg[prg_size - 8192u], 0, 508);
            rom_prg[prg_size - 8192u + 508] = 0x2a;
            rom_prg[prg_size - 8192u + 509] = 0xda;
            rom_prg[prg_size - 8192u + 510] = 0x07;
            rom_prg[prg_size - 8192u + 511] = 0x38;
            rom_chr[chr_size - 4] = 0x22;
            rom_chr[chr_size - 3] = 0x63;
            rom_chr[chr_size - 2] = 0x37;
            rom_chr[chr_size - 1] = 0x4f;
        }
        if (mapper == 1 && prg_size == 256u * 1024u &&
            chr_size == 0u && std::getenv("RETRODE_MOCK_NES_FAXANADU_EU")) {
            // Original Sanni entry exists, but deliberately no matching
            // fingerprint in the mock. Full ROM CRC should still verify.
            rom_prg[prg_size - 4] = 0x4a;
            rom_prg[prg_size - 3] = 0x0f;
            rom_prg[prg_size - 2] = 0xd2;
            rom_prg[prg_size - 1] = 0x99;
        }
        if (mapper == 268 && std::getenv("RETRODE_MOCK_NES_METAL_STORM")) {
            // Synthetic 512 KiB PRG only. Four-byte CRC patches reproduce
            // measured probe and independent reference CRC, not game data.
            std::memset(&rom_prg[0], 0, 512);
            rom_prg[508] = 0x47;
            rom_prg[509] = 0x81;
            rom_prg[510] = 0x49;
            rom_prg[511] = 0xca;
            std::memset(&rom_prg[prg_size - 8192u], 0, 512);
            if (!std::getenv("RETRODE_MOCK_NES_METAL_STORM_BAD_CRC")) {
                rom_prg[prg_size - 4u] = 0x2f;
                rom_prg[prg_size - 3u] = 0xef;
                rom_prg[prg_size - 2u] = 0xc9;
                rom_prg[prg_size - 1u] = 0x9b;
            }
            if (std::getenv("RETRODE_MOCK_NES_METAL_STORM_BAD_PROBE"))
                rom_prg[prg_size - 8192u] = 1u;
        }
        // Emulate Metal Storm's uninformative $E000 probe window.
        // The rest is synthetic, not a copy of a commercial ROM.
        if (mapper == 4 && std::getenv("RETRODE_MOCK_NES_CONSTANT_LAST"))
            std::memset(&rom_prg[prg_size - 8192u], 0, 512);
        const char *no_safe = std::getenv("RETRODE_MOCK_NES_NO_CONFLICT_SAFE");
        if (no_safe && mapper == 2)
            for (unsigned i = prg_size - 16384u; i < prg_size; ++i)
                rom_prg[i] = 0xff;
        if (no_safe && (mapper == 3 || mapper == 7)) {
            for (unsigned i = 0; i < prg_size; ++i) rom_prg[i] = 0xff;
            // Avoid "empty slot" fast-probe while offering no safe 0..3 value.
            rom_prg[0] = 0xfe;
            rom_prg[0x6000] = 0xfe;
        }
        // A successful initial bank followed by a missing target value:
        // catch stale busConflict flags without depending on ROM CRC.
        if (std::getenv("RETRODE_MOCK_NES_LATE_CONFLICT_MISS")) {
            if (mapper == 94) {
                for (unsigned i = prg_size - 16384u; i < prg_size; ++i)
                    if (rom_prg[i] == 4u) rom_prg[i] = 0xfeu;
            } else if (mapper == 66) {
                for (unsigned i = 0; i < prg_size; ++i)
                    if (rom_prg[i] == 1u) rom_prg[i] = 0xfeu;
            }
        }
        return;
    }
    char const *geometry = std::getenv("RETRODE_MOCK_NES_SIZE");
    unsigned multiplier = 7u, bias = 0u;
    if (geometry && std::strcmp(geometry, "16-0") == 0) {
        chr_size = 0; multiplier = 9u; bias = 1u;
    }
    if (geometry && std::strcmp(geometry, "32-0") == 0) {
        prg_size = 32768; chr_size = 0; multiplier = 17u; bias = 3u;
    }
    if (geometry && std::strcmp(geometry, "32-8") == 0) {
        prg_size = 32768; multiplier = 13u; bias = 2u;
    }
    for (unsigned i = 0; i < sizeof(prg); ++i)
        prg[i] = static_cast<unsigned char>((i * multiplier + (i >> 8) + bias) & 255u);
    for (unsigned i = 0; i < sizeof(chr); ++i)
        chr[i] = static_cast<unsigned char>((i * 11u + 3u) & 255u);
    char const *bad = std::getenv("RETRODE_MOCK_NES_BAD");
    if (bad && std::strcmp(bad, "empty") == 0) {
        std::memset(prg, 0xff, sizeof(prg));
        std::memset(chr, 0xff, sizeof(chr));
    }
    if (bad && std::strcmp(bad, "unknown") == 0) {
        prg[0] ^= 0x5a;
        prg[0x2000] ^= 0x5a;
        prg[0x6000] ^= 0x5a;
    }
}
unsigned char mapped_prg(unsigned address)
{
    if (mapper == 29 || mapper == 74) {
        // Only the power-on probe windows matter: no writes are permitted.
        if (address >= 0xe000u)
            return rom_prg[prg_size - 8192u + (address & 0x1fffu)];
        return rom_prg[address & 0x7fffu];
    }
    if (mapper == 252 || mapper == 253) {
        const unsigned page = address < 0xa000u ? 0u : address < 0xc000u ? wx_prg :
            address < 0xe000u ? 30u : 31u;
        return rom_prg[(page * 8192u + (address & 0x1fffu)) % prg_size];
    }
    if (mapper == 60)
        return rom_prg[(reset_bank * 16384u + (address & 0x3fffu)) % prg_size];
    if (mapper == 233)
        return rom_prg[(reset_bank * 524288u + ax_bank * 32768u +
                        (address & 0x7fffu)) % prg_size];
    if (mapper == 224) {
        // Independent KT-008 mapping: D2 of R0 is PRG A19 for the
        // approved 1 MiB geometry, low six bits from MMC3 R6.
        unsigned bank = address < 0xa000u ? (mmc_prg_bank & 63u) :
            (address < 0xc000u ? 0u : (address < 0xe000u ? 62u : 63u));
        bank |= (mk224_regs[0] & 4u) << 4;
        return rom_prg[(bank * 8192u + (address & 0x1fffu)) % prg_size];
    }
    if (mapper == 331) {
        unsigned outer = (ns331_ctrl & 3u) << 3;
        unsigned page = (ns331_ctrl & 8u) ?
            (ns331_regs[0] & 6u) | ((address >> 14) & 1u) :
            (address < 0xc000u ? ns331_regs[0] & 7u : 7u);
        return rom_prg[((outer | page) * 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 175) {
        if (address == 0xfffcu) ks175_prg = ks175_pending;
        const unsigned bank = address >= 0xe000u ? ks175_pending : ks175_prg;
        return rom_prg[(bank * 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 246) {
        unsigned bank = ce246_prg[(address >> 13) & 3u];
        // GAL forces A17 high at the vector-address aliases.
        if ((address & 0xffe4u) == 0xffe4u) bank |= 16u;
        return rom_prg[(bank * 8192u + (address & 0x1fffu)) % prg_size];
    }
    if (mapper == 446) {
        unsigned bank = address < 0xa000u ? smd172_prg : address < 0xc000u ? smd172_prg + 1u :
            (prg_size == 1024u * 1024u ? 30u : 62u) + ((address >> 13) & 1u);
        return rom_prg[(bank * 8192u + (address & 0x1fffu)) % prg_size];
    }
    if (mapper == 43) {
        if (address >= 0x6000u && address < 0x8000u)
            return rom_prg[(fds43_swap ? 0u : 2u) * 8192u + (address & 0x1fffu)];
        const unsigned bank = address < 0xa000u ? 1u : address < 0xc000u ? 0u :
            address < 0xe000u ? fds43_bank : (fds43_swap ? 8u : 9u);
        return rom_prg[bank * 8192u + (address & 0x1fffu)];
    }
    if (mapper == 55) {
        if (address >= 0x8000u) return rom_prg[address - 0x8000u];
        if (address >= 0x6000u && address < 0x7000u)
            return rom_prg[32768u + (address & 0x7ffu)];
        return 0u; // RAM/open bus, not part of ROM.
    }
    if (mapper == 42 || mapper == 120 || mapper == 125) {
        if (address >= 0x6000u && address < 0x8000u)
            return rom_prg[(direct_prg[0] * 8192u + (address & 0x1fffu)) % prg_size];
        if (mapper == 125 && address >= 0xc000u && address < 0xe000u)
            return 0u; // actual volatile RAM, never a ROM bank
        return rom_prg[(prg_size - 32768u + (address & 0x7fffu)) % prg_size];
    }
    if (mapper == 40) {
        unsigned bank = address < 0xa000u ? 4u :
            address < 0xc000u ? 5u : address < 0xe000u ? direct_prg[0] : 7u;
        return rom_prg[bank * 8192u + (address & 0x1fffu)];
    }
    if (mapper == 50) {
        unsigned bank = address < 0xa000u ? 8u :
            address < 0xc000u ? 9u : address < 0xe000u ? direct_prg[0] : 11u;
        return rom_prg[bank * 8192u + (address & 0x1fffu)];
    }
    unsigned offset = address - 0x8000u;
    if (mapper == 45u) {
        unsigned window = offset >> 13;
        unsigned inner = window < 2u ? cyclic_prg[window] : 62u + (window - 2u);
        unsigned bank = (inner & (~cyclic_reg[3] & 63u)) | cyclic_reg[1] |
                        ((cyclic_reg[2] & 0xc0u) << 2);
        return rom_prg[(bank * 8192u + (offset & 0x1fffu)) % prg_size];
    }
    if (mapper == 87 || mapper == 184 || mapper == 122 || mapper == 185) return rom_prg[offset % prg_size];
    if (mapper == 168) {
        const unsigned bank = address < 0xc000u ? ux_bank : 3u;
        return rom_prg[(bank * 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 245) {
        const unsigned outer = (family_chr[0] & 2u) << 5;
        const unsigned bank = outer | (address < 0xa000u ? (mmc_prg_bank & 63u) :
            (address < 0xc000u ? 0u : (address < 0xe000u ? 62u : 63u)));
        return rom_prg[(bank * 8192u + (address & 0x1fffu)) % prg_size];
    }
    if (mapper == 399) {
        const unsigned bank = address < 0xc000u ? ax_bank * 2u + ((address >> 13) & 1u) :
            (address >= 0xe000u ? prg_size / 8192u - 1u : 0u);
        return rom_prg[(bank * 8192u + (address & 0x1fffu)) % prg_size];
    }
    if (mapper == 104) {
        const unsigned bank = pegasus_outer * 16u + (address < 0xc000u ? pegasus_inner : 15u);
        return rom_prg[(bank * 16384u + (offset & 0x3fffu)) % prg_size];
    }
    if (mapper == 91) {
        const unsigned bank = address < 0xa000u ? jy91_prg : (address < 0xc000u ? 0u : (address >> 13) & 1u ? 15u : 14u);
        return rom_prg[(bank * 8192u + (offset & 0x1fffu)) % prg_size];
    }
    if (family_pulse(mapper)) {
        if (mapper == 57 || mapper == 289 || mapper == 332)
            return rom_prg[(ux_bank * 16384u + (offset & 0x3fffu)) % prg_size];
        return rom_prg[(ax_bank * 32768u + offset) % prg_size];
    }
    if (mapper == 31)
        return rom_prg[(nsf_banks[offset >> 12] * 4096u + (offset & 0xfffu)) % prg_size];
    if (mapper == 228 || mapper == 107 || mapper == 62 || mapper == 519)
        return rom_prg[(ax_bank * 32768u + offset) % prg_size];
    if (mapper == 114 || mapper == 182 || mapper == 286) {
        unsigned bank = address < 0xa000u ? mmc_prg_bank :
            (address >= 0xe000u ? prg_size / 8192u - 1u : (address >> 13) & 3u);
        return rom_prg[(bank * 8192u + (address & 0x1fffu)) % prg_size];
    }
    if (mapper == 236) {
        const unsigned bank = chr_size ? realtec_inner : (realtec_outer * 8u + (realtec_inner & 7u));
        return rom_prg[(bank * 16384u + (offset & 0x3fffu)) % prg_size];
    }
    if (mapper == 290) {
        const unsigned bank = ntd03_nrom128 ? ntd03_prg : (ntd03_prg & ~1u) + (offset >> 14);
        return rom_prg[(bank * 16384u + (offset & 0x3fffu)) % prg_size];
    }
    if (family_address(mapper)) {
        if (mapper == 229 && ux_bank == 0u)
            return rom_prg[offset];
        if (mapper == 58 || mapper == 201 || mapper == 213 || mapper == 227 || mapper == 235 || mapper == 288)
            return rom_prg[(ax_bank * 32768u + offset) % prg_size];
        if (mapper == 221)
            return rom_prg[((ntdec221_outer | ntdec221_inner) * 16384u +
                            (offset & 0x3fffu)) % prg_size];
        return rom_prg[(ux_bank * 16384u + (offset & 0x3fffu)) % prg_size];
    }
    if (mapper == 80 || mapper == 82 || mapper == 207 || mapper == 552) {
        unsigned bank = address < 0xa000u ? direct_prg[0] :
            (address >= 0xe000u ? prg_size / 8192u - 1u : (address >> 13) & 3u);
        return rom_prg[(bank * 8192u + (address & 0x1fffu)) % prg_size];
    }
    if (mapper == 396) {
        unsigned bank = multicart396_outer * 8u + (address < 0xc000u ? multicart396_inner : 7u);
        return rom_prg[(bank * 16384u + (offset & 0x3fffu)) % prg_size];
    }
    if (mapper == 97)
        return rom_prg[((address < 0xc000u ? 15u : ux_bank) * 16384u +
                        (offset & 0x3fffu)) % prg_size];
    if (mapper == 162 || mapper == 163)
        return rom_prg[((asic162_outer * 16u + asic162_inner) * 32768u + offset) % prg_size];
    if (mapper == 178)
        return rom_prg[((fs305_outer * 4u + fs305_inner / 2u) * 32768u + offset) % prg_size];
    if (mapper == 46)
        return rom_prg[((((cd46_outer & 15u) << 1) | (cd46_inner & 1u)) * 32768u + offset) % prg_size];
    if (mapper == 312)
        return rom_prg[((address < 0xc000u ? ux_bank : 7u) * 16384u +
                        (offset & 0x3fffu)) % prg_size];
    if (mapper == 232)
        return rom_prg[((quattro_outer * 4u + (address < 0xc000u ? quattro_inner : 3u)) *
                        16384u + (offset & 0x3fffu)) % prg_size];
    if (mapper == 470)
        return rom_prg[((aorom470_outer * 8u + ax_bank) * 32768u + offset) % prg_size];
    if (family_low(mapper))
        return rom_prg[(ax_bank * 32768u + offset) % prg_size];
    if (mapper == 105) {
        unsigned bank = (address >> 14) & 1u;
        if (nwc_init == 2u) {
            if (!(mmc1_chr & 8u)) bank |= mmc1_chr & 6u;
            else if ((mmc1_ctrl & 12u) == 12u)
                bank = address < 0xc000u ? 8u | (mmc1_bank & 7u) : 15u;
            else if ((mmc1_ctrl & 12u) == 8u)
                bank = address < 0xc000u ? 8u : 8u | (mmc1_bank & 7u);
            else bank |= 8u | (mmc1_bank & 6u);
        }
        return rom_prg[(bank * 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 1 || mapper == 155) {
        unsigned bank = address < 0xc000u ? mmc1_bank : prg_size / 16384u - 1u;
        if (prg_size == 512u * 1024u) {
            // SUROM high half selected by CHR register bit 4.
            bank = (bank & 15u) | ((mmc1_chr & 0x10u) ? 16u : 0u);
        }
        return rom_prg[(bank * 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 2 || mapper == 71) {
        unsigned bank = address < 0xc000u ? ux_bank : prg_size / 16384u - 1u;
        return rom_prg[(bank * 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 3 || mapper == 13 || (mapper == 206 && prg_size == 32768u)) return rom_prg[offset % prg_size];
    if (mapper == 268) {
        // Test the generated outer-bank sequence independently of inner
        // banks; this simplified 512 KiB fixture is not a full ASIC model.
        if (address < 0xa000u) {
            unsigned bank = (smd_outer[0] & 3u) * 16u + (mmc_prg_bank & 15u);
            if (smd_submapper >= 2u) {
                // Decode independently from the generated bank operands.
                const unsigned r0 = smd_outer[0], r1 = smd_outer[1];
                const unsigned mask = 15u | ((r0 & 0x40u) ? 0u : 16u) |
                    ((r1 & 0x80u) ? 0u : 32u) | ((r1 & 0x40u) ? 64u : 0u) |
                    ((r1 & 0x20u) ? 128u : 0u);
                unsigned outer = (r0 << 4) & 0x70u;
                if (smd_submapper <= 3u)
                    outer |= ((r1 << 4) & 0x80u) | ((r1 << 6) & 0x100u) |
                        ((r1 << 8) & 0x200u) | ((r0 << 6) & 0xc00u);
                else if (smd_submapper <= 5u)
                    outer |= (r0 << 3) & 0x180u;
                else if (smd_submapper >= 10u || smd_submapper <= 7u)
                    outer |= ((r1 << 3) & 0x80u) | ((r1 << 6) & 0x300u) |
                        ((r0 << 6) & 0xc00u);
                // Submapper 8/9: secondary latch remains at reset zero.
                bank = (outer & ~mask) | (mmc_prg_bank & mask);
                if (smd_submapper == 6u || smd_submapper == 7u) {
                    const unsigned half = prg_size / 16384u;
                    bank = (bank & (half - 1u)) |
                        ((r0 & 0x80u) && (r0 & 8u) ? half : 0u);
                }
            }
            return rom_prg[(bank * 8192u + (address & 0x1fffu)) % prg_size];
        }
        if (address >= 0xe000u)
            return rom_prg[prg_size - 8192u + (address & 0x1fffu)];
        return rom_prg[offset % prg_size];
    }
    if (mapper == 153) {
        const unsigned outer = bandai153_outer[(address >> 12) & 3u];
        const unsigned bank = outer * 16u + (address < 0xc000u ? ux_bank : 15u);
        return rom_prg[(bank * 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 16 || mapper == 157 || mapper == 159) {
        const unsigned bank = address < 0xc000u ? ux_bank : prg_size / 16384u - 1u;
        return rom_prg[(bank * 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 5 && address < 0xc000u) {
        unsigned bank = direct_prg[(address - 0x8000u) >> 13];
        return rom_prg[(bank * 8192u + (address & 0x1fffu)) % prg_size];
    }
    if ((mapper == 19 || mapper == 532) && address < 0xa000u)
        return rom_prg[(direct_prg[0] * 8192u + (address & 0x1fffu)) % prg_size];
    if (mapper == 28)
        return rom_prg[(ax_bank * 32768u + offset) % prg_size];
    if (mapper == 203)
        return rom_prg[(ux_bank * 16384u + (offset & 0x3fffu)) % prg_size];
    if (family_latch(mapper)) {
        if (mapper == 144 || mapper == 34 || mapper == 39 || mapper == 96 ||
            mapper == 15 || mapper == 77 || mapper == 241 || mapper == 148)
            return rom_prg[(ax_bank * 32768u + offset) % prg_size];
        unsigned bank;
        if (mapper == 92)
            bank = address < 0xc000u ? 0u : ux_bank;
        else if (mapper == 180)
            bank = address < 0xc000u ? 0u : ux_bank;
        else
            bank = address < 0xc000u ? ux_bank : prg_size / 16384u - 1u;
        return rom_prg[(bank * 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 177)
        return rom_prg[(ax_bank * 32768u + offset) % prg_size];
    if (mapper == 23 && vrc23_swapped && address < 0xa000u)
        return rom_prg[prg_size - 16384u + (address & 0x1fffu)];
    if (family_direct(mapper)) {
        if (mapper == 24 || mapper == 26 || mapper == 67 || mapper == 68 || mapper == 73) {
            unsigned bank = address < 0xc000u ? direct_prg[0] : prg_size / 16384u - 1u;
            return rom_prg[(bank * 16384u + (address & 0x3fffu)) % prg_size];
        }
        if (address < 0xc000u) {
            unsigned window = (address - 0x8000u) >> 13;
            return rom_prg[(direct_prg[window] * 8192u + (address & 0x1fffu)) % prg_size];
        }
        return rom_prg[(prg_size - 16384u + (address & 0x3fffu)) % prg_size];
    }
    if (mapper == 10) {
        if (address < 0xc000u)
            return rom_prg[(mmc_prg_bank * 16384u + (address & 0x3fffu)) % prg_size];
        return rom_prg[prg_size - 16384u + (address & 0x3fffu)];
    }
    if (family_outer(mapper) && address < 0xa000u)
        return rom_prg[(outer_prg_bank(mmc_prg_bank) * 8192u + (address & 0x1fffu)) % prg_size];
    if (mapper == 4 || mapper == 206 || family_new(mapper)) {
        if (address < 0xa000u)
            return rom_prg[(mmc_prg_bank * 8192u + (address & 0x1fffu)) % prg_size];
        if (address >= 0xe000u)
            return rom_prg[prg_size - 8192u + (address & 0x1fffu)];
        return rom_prg[offset % prg_size];
    }
    if (mapper == 7 || mapper == 11 || mapper == 66)
        return rom_prg[(ax_bank * 32768u + offset) % prg_size];
    return prg[offset % prg_size];
}
unsigned char mapped_chr(unsigned address)
{
    if (mapper == 252 || mapper == 253) {
        if ((wx_chr & wx_mask) == wx_compare) return 0x5au;
        return rom_chr[(wx_chr * 1024u + (address & 0x3ffu)) % chr_size];
    }
    if (mapper == 60)
        return rom_chr[(reset_bank * 8192u + (address & 0x1fffu)) % chr_size];
    if (mapper == 195 && address >= 0x1000u && address < 0x1400u) {
        const unsigned bank = family_chr[2];
        // Documented power-on mapping: banks 28-2B are RAM.
        if (fs303_overlay && (bank & 0xfcu) == 0x28u) return 0x5au;
        return rom_chr[(bank * 1024u + (address & 0x3ffu)) % chr_size];
    }
    if (mapper == 165 && address >= 0x1000u) {
        const unsigned value = family_chr[wx165_fe ? 4u : 2u];
        if ((address & 0x1ff0u) == 0x1fd0u) wx165_fe = false;
        if ((address & 0x1ff8u) == 0x1fe8u) wx165_fe = true;
        if (!value) return 0x5au; // CHR-RAM, deliberately not ROM data.
        return rom_chr[((value >> 2) * 4096u + (address & 0xfffu)) % chr_size];
    }
    if (mapper == 224 && address >= 0x1000u && address < 0x1400u)
        return rom_chr[(mmc_chr_bank * 1024u + (address & 0x3ffu)) % chr_size];
    if (mapper == 331) {
        unsigned bank = ((ns331_ctrl & 3u) << 5) | (ns331_regs[address >> 12] >> 3);
        return rom_chr[(bank * 4096u + (address & 0xfffu)) % chr_size];
    }
    if (mapper == 175) return rom_chr[(ks175_pending * 8192u + address) % chr_size];
    if (mapper == 246) return rom_chr[(ce246_chr[address >> 11] * 2048u + (address & 0x7ffu)) % chr_size];
    if (mapper == 185) return cn185_selected ? rom_chr[address % chr_size] : 0xffu;
    if (mapper == 40 || mapper == 43 || mapper == 55) return rom_chr[address % chr_size];
    if (mapper == 46)
        return rom_chr[((((cd46_outer & 0xf0u) >> 1) | ((cd46_inner & 0x70u) >> 4)) * 8192u + address) % chr_size];
    if (mapper == 114 || mapper == 182)
        return rom_chr[((scrambled_chr_outer * 256u + mmc_chr_bank) * 1024u + (address & 0x3ffu)) % chr_size];
    if (mapper == 286)
        return rom_chr[(cn_bank * 2048u + (address & 0x7ffu)) % chr_size];
    if (mapper == 189 && address >= 0x1000u && address < 0x1400u)
        return rom_chr[(mmc_chr_bank * 1024u + (address & 0x3ffu)) % chr_size];
    if (mapper == 42) return rom_chr[(cn_bank * 8192u + address) % chr_size];
    if (mapper == 67)
        return rom_chr[(direct_chr[0] * 2048u + (address & 0x7ffu)) % chr_size];
    if (mapper == 75)
        return rom_chr[(direct_chr[0] * 4096u + (address & 0xfffu)) % chr_size];
    if (mapper == 45) {
        unsigned bank = mmc_chr_bank | cyclic_reg[0] | ((cyclic_reg[2] & 0x30u) << 4);
        return rom_chr[(bank * 1024u + (address & 0x3ffu)) % chr_size];
    }
    if (mapper == 77)
        return address < 0x800u ? rom_chr[(cn_bank * 2048u + address) % chr_size] : 0xffu;
    if (mapper == 80 || mapper == 82 || mapper == 207 || mapper == 552) {
        if (address < 0x1000u)
            return rom_chr[(direct_chr[address >> 11] * 1024u +
                            (address & 0x7ffu)) % chr_size];
        return rom_chr[address % chr_size];
    }
    if (mapper == 91) return rom_chr[(jy91_chr * 2048u + (address & 0x7ffu)) % chr_size];
    if (mapper == 184 || mapper == 122)
        return rom_chr[(cn_bank * 4096u + (address & 0xfffu)) % chr_size];
    if (family_pulse(mapper) || mapper == 228 || mapper == 62 || mapper == 519 || family_address(mapper) || family_low(mapper))
        return rom_chr[(cn_bank * 8192u + address) % chr_size];
    if (mapper == 1 || mapper == 155)
        return rom_chr[((mmc1_chr & 0x1eu) * 4096u + address) % chr_size];
    if (mapper == 3 || mapper == 11 || mapper == 66)
        return rom_chr[(cn_bank * 8192u + address) % chr_size];
    if (mapper == 5)
        return rom_chr[(direct_chr[0] * 8192u + address) % chr_size];
    if (mapper == 16 || mapper == 159)
        return rom_chr[(direct_chr[0] * 1024u + (address & 0x3ffu)) % chr_size];
    if (mapper == 19 || mapper == 532) {
        if (!namco_chr_rom && direct_chr[address >> 10] >= 0xe0u) return 0xffu;
        return rom_chr[(direct_chr[address >> 10] * 1024u + (address & 0x3ffu)) % chr_size];
    }
    if (mapper == 35 || mapper == 90 || mapper == 209 || mapper == 211)
        return rom_chr[(direct_chr[0] * 8192u + address) % chr_size];
    if (family_latch(mapper))
        return rom_chr[(cn_bank * 8192u + address) % chr_size];
    if (family_direct(mapper)) {
        if (mapper == 85)
            return rom_chr[(direct_chr[address >> 10] * 1024u + (address & 0x3ffu)) % chr_size];
        if (mapper == 33 || mapper == 48)
            return rom_chr[(direct_chr[0] * 2048u + (address & 0x7ffu)) % chr_size];
        if (mapper == 68) {
            unsigned window = address >> 11;
            return rom_chr[(direct_chr[window] * 2048u + (address & 0x7ffu)) % chr_size];
        }
        return rom_chr[(direct_chr[0] * 1024u + (address & 0x3ffu)) % chr_size];
    }
    if (mapper == 9 || mapper == 10) {
        // The dump reads the lower pattern table. MMC2 recognizes
        // exactly FD8/FE8, MMC4 the entire eight-byte trigger ranges.
        // Sample using the previous latch, then switch for the next byte.
        const unsigned bank = family_chr[mmc2_fe ? 1u : 0u];
        if (mapper == 9 ? address == 0x0fd8u :
                          (address & 0x1ff8u) == 0x0fd8u)
            mmc2_fe = false;
        if (mapper == 9 ? address == 0x0fe8u :
                          (address & 0x1ff8u) == 0x0fe8u)
            mmc2_fe = true;
        return rom_chr[(bank * 4096u + (address & 0xfffu)) % chr_size];
    }
    if (mapper == 69)
        return rom_chr[(family_chr[0] * 1024u + (address & 0x3ffu)) % chr_size];
    if (mapper == 76)
        return rom_chr[(family_chr[2] * 2048u + (address & 0x7ffu)) % chr_size];
    if (mapper == 88 || mapper == 154) {
        if (address < 0x800u)
            return rom_chr[((family_chr[0] & ~1u) * 1024u + address) % chr_size];
        if (address >= 0x1000u && address < 0x1800u) {
            unsigned reg = 2u + ((address - 0x1000u) >> 10);
            return rom_chr[((64u | (family_chr[reg] & 63u)) * 1024u +
                            (address & 0x3ffu)) % chr_size];
        }
    }
    if (family_outer(mapper))
        return rom_chr[(outer_chr_bank(mmc_chr_bank) * 1024u + (address & 0x3ffu)) % chr_size];
    if (family_mmc3(mapper) && address >= 0x1000u && address < 0x1400u)
        return rom_chr[(family_chr[2] * 1024u + (address & 0x3ffu)) % chr_size];
    if (family_mmc3(mapper)) return rom_chr[address % chr_size];
    if ((mapper == 4 || mapper == 206) && address >= 0x1000u && address < 0x1400u)
        return rom_chr[(mmc_chr_bank * 1024u + address - 0x1000u) % chr_size];
    if (mapper == 4 || mapper == 206) return rom_chr[address % chr_size];
    return chr[address];
}
void record_log(const char *variable, unsigned addr, unsigned size, int mode)
{
    const char *path = std::getenv(variable);
    if (!path) return;
    std::FILE *out = std::fopen(path, "a");
    if (!out) return;
    std::fprintf(out, "%u %u %d\n", addr, size, mode);
    std::fclose(out);
}
}
extern "C" int nes_read(std::uint16_t address, void *buf,
                        std::uint16_t size, int mode)
{
    init();
    if (!buf) return -1;
    record_log("RETRODE_MOCK_NES_READLOG", address, size, mode);
    const char *failed_mode = std::getenv("RETRODE_MOCK_NES_FAIL_READ_MODE");
    if (failed_mode && std::atoi(failed_mode) == mode)
        return -1;
    if (mode == NES_MODE_PRG_PULSE || mode == NES_MODE_CHR_PULSE) {
        const bool chr = mode == NES_MODE_CHR_PULSE;
        if (size != 512u || !family_pulse(mapper) ||
            (chr ? (mapper != 57u && mapper != 332u) :
             (mapper != 57u && mapper != 226u && mapper != 289u && mapper != 332u)))
            return -1;
        const unsigned needed = mapper == 332u && !chr ? 1u : 2u;
        if (pulse_writes != needed || (chr ? address >= 0x2000u : address < 0x8000u))
            return -1;
        for (unsigned n = 0; n < size; ++n)
            static_cast<unsigned char *>(buf)[n] = chr ?
                mapped_chr(address + n) : mapped_prg(address + n);
        pulse_writes = 0;
        return size;
    }
    if (mode == NES_MODE_CHR_M2) {
        if (mapper != 45 || size != 512u || !cyclic_started || cyclic_writes != 4u ||
            (address != 0x1000u && address != 0x1200u) || mmc_mode != 2u) return -1;
        for (unsigned n = 0; n < size; ++n)
            static_cast<unsigned char *>(buf)[n] = mapped_chr(address + n);
        cyclic_writes = 0;
        return size;
    }
    if (mode == NES_MODE_PRG) {
        if (mapper == 45 && cyclic_started) {
            if (size != 512u || cyclic_writes != 4u) return -1;
            cyclic_writes = 0;
        }
        if (address < 0x8000u &&
            !(mapper == 55 && address >= 0x6000u && static_cast<unsigned>(address) + size <= 0x7000u) &&
            !((mapper == 43 || mapper == 42 || mapper == 120 || mapper == 125) &&
              address >= 0x6000u && static_cast<unsigned>(address) + size <= 0x8000u))
            return -1;
        if (static_cast<unsigned>(address) + size > 0x10000u) return -1;
        for (unsigned n = 0; n < size; ++n)
            static_cast<unsigned char *>(buf)[n] =
                mapped_prg(static_cast<unsigned>(address) + n);
        return size;
    }
    if (mode == NES_MODE_CHR) {
        if (static_cast<unsigned>(address) + size >
            (mapper == 3 || mapper == 4 ? 8192u : chr_size)) return -1;
        if ((mapper != 3 && mapper != 4) && !chr_size) return -1;
        for (unsigned n = 0; n < size; ++n)
            static_cast<unsigned char *>(buf)[n] =
                mapped_chr(static_cast<unsigned>(address) + n);
        return size;
    }
    return -1;
}
extern "C" int nes_write(std::uint16_t address, void *buf,
                         std::uint16_t size, int mode)
{
    init();
    // Log attempts before any mock validation: rejected writes are still
    // bus operations from the caller's point of view.
    record_log("RETRODE_MOCK_NES_WRITE_ATTEMPTS", address,
               buf && size ? *static_cast<unsigned char *>(buf) : 0u, mode);
    if (mapper == 29 || mapper == 74) {
        // Log even rejected attempts, so a failed write cannot masquerade
        // as a successful pre-write safety rejection in the regression.
        record_log("RETRODE_MOCK_NES_WRITELOG", address,
                   buf && size ? *static_cast<unsigned char *>(buf) : 0u, mode);
        return -1;
    }
    if (!buf || size != 1) return -1;
    if (mapper == 252 || mapper == 253) {
        const unsigned value = *static_cast<unsigned char *>(buf);
        if (std::getenv("RETRODE_MOCK_NES_WRITE_FAIL")) return -1;
        if (mode == NES_MODE_PRG) {
            if (address == 0xa010u && value < 32u) wx_prg = value;
            else if (address == 0xb000u && value < 16u)
                wx_chr = (wx_chr & ~15u) | value;
            else if (address == 0xb004u && value < 32u)
                wx_chr = (wx_chr & 15u) | (value << 4);
            else return -1;
        } else if (mapper == 253 && mode == NES_MODE_CHR &&
                   address == 0 && value == mapped_chr(0)) {
            if (wx_chr != 0x88u && wx_chr != 0xc8u) return -1;
            if (!std::getenv("RETRODE_MOCK_NES_FIXED_OVERLAY")) {
                wx_mask = wx_chr == 0x88u ? 0xfcu : 0xfeu;
                wx_compare = wx_chr == 0x88u ? 0x4cu : 0x04u;
            }
        } else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 60) return -1; // no CPU register write is valid
    if (mapper == 233) {
        const unsigned value = *static_cast<unsigned char *>(buf);
        if (mode != NES_MODE_PRG || address < 0x8000u ||
            value >= 32u || (value & 1u) || mapped_prg(address) != value ||
            std::getenv("RETRODE_MOCK_NES_WRITE_FAIL")) return -1;
        ax_bank = value / 2u;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 195 && mode == NES_MODE_CHR) {
        const unsigned value = *static_cast<unsigned char *>(buf);
        if (!fs303_wram_disabled || family_chr[2] != 0xcau ||
            address != 0x1000u || value != mapped_chr(address) ||
            std::getenv("RETRODE_MOCK_NES_WRITE_FAIL")) return -1;
        fs303_overlay = false;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mode == NES_MODE_REG) {
        const unsigned value = *static_cast<unsigned char *>(buf);
        if (std::getenv("RETRODE_MOCK_NES_WRITE_FAIL") ||
            std::getenv("RETRODE_MOCK_NES_NO_REG_STROBE")) return -1;
        if (mapper == 67 && address == 0xf800u && value < 8u)
            direct_prg[0] = value;
        else if (mapper == 75 && address == 0xe000u && value < 16u)
            direct_chr[0] = (direct_chr[0] & 16u) | value;
        else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (family_pulse(mapper)) {
        const unsigned value = *static_cast<unsigned char *>(buf);
        if (std::getenv("RETRODE_MOCK_NES_WRITE_FAIL")) return -1;
        if (mapper == 59) {
            if (mode != NES_MODE_ADDR_STROBE || address < 0x8000u ||
                mapped_prg(address) != value) return -1;
            ax_bank = (address >> 5) & 3u;
            cn_bank = address & 7u;
        } else {
            if (mode != NES_MODE_PRG_PULSE) return -1;
            switch (mapper) {
            case 57:
                if (address == 0x8800u) pulse_reg = value;
                else if (address == 0x8000u) {
                    ux_bank = pulse_reg >> 5;
                    cn_bank = (pulse_reg & 7u) | ((value & 0x40u) >> 3);
                } else return -1;
                break;
            case 226:
                if (address == 0x8001u && value < 2u) pulse_high = value;
                else if (address == 0x8000u)
                    ax_bank = ((value & 31u) | ((value & 0x80u) >> 2) |
                               (pulse_high << 6)) >> 1;
                else return -1;
                break;
            case 237:
                if (address != 0x8000u || (value & 0xc0u) != 0xc0u) return -1;
                ax_bank = value & 31u;
                break;
            case 289:
                if (address == 0x6000u && !value) {}
                else if (address == 0x6001u) ux_bank = value;
                else return -1;
                break;
            case 314:
                if (address == 0x5000u && value == 0x80u) {}
                else if (address == 0x5001u && (value & 0x80u)) ax_bank = value & 63u;
                else return -1;
                break;
            case 332:
                if (address == 0x6001u && (value & 0xf8u) == 0x30u)
                    pulse_reg = value & 7u;
                else if (address == 0x6000u) {
                    ux_bank = (value & 7u) | ((value & 0x40u) >> 3);
                    cn_bank = pulse_reg | ((value & 0x40u) >> 3);
                } else return -1;
                break;
            default: return -1;
            }
        }
        ++pulse_writes;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mode != NES_MODE_PRG ||
        (address < 0x8000u && mapper != 224 && mapper != 268 && mapper != 5 &&
         mapper != 16 && !family_outer(mapper) && !family_low(mapper) &&
         !(mapper == 28 && address == 0x5000u)))
        return -1;
    const char *fault = std::getenv("RETRODE_MOCK_NES_WRITE_FAIL");
    if (fault) return -1;
    const unsigned value = *static_cast<unsigned char *>(buf);
    if (mapper == 268) {
        const bool no_prg_ram = std::getenv("RETRODE_MOCK_NES_METAL_STORM") != NULL;
        if (address == 0xa001u && (value == 0u || (no_prg_ram && value == 0x80u))) {
            smd_wram_enabled = value == 0x80u;
        } else if (address >= smd_window && address < smd_window + 4u) {
            if (smd_wram_enabled && !no_prg_ram) return -1;
            const unsigned reg = address - smd_window;
            if (smd_submapper <= 1u) {
                if ((reg == 0u && value > 3u) ||
                    (reg == 1u && value != 0x60u) ||
                    (reg >= 2u && value != 0u)) return -1;
            } else {
                const unsigned r0_mask = smd_submapper <= 3u ? 7u :
                    smd_submapper <= 5u ? 0x37u :
                    smd_submapper <= 7u ? 0x8fu : 7u;
                if ((reg == 0u && (value & ~r0_mask)) ||
                    (reg == 0u && smd_submapper >= 6u && smd_submapper <= 7u &&
                     !(value & 0x80u)) ||
                    (reg == 1u && ((value & 0x60u) != 0x60u ||
                                   (value & ~(smd_submapper <= 3u ? 0x6eu : 0x60u)))) ||
                    (reg >= 2u && value != 0u)) return -1;
            }
            smd_outer[reg] = value;
            smd_seen |= 1u << reg;
        } else if (no_prg_ram && address >= 0x5000u && address < 0x5004u) {
            // The other decode window is unconnected on the submapper-0
            // no-PRG-RAM fixture. Record it, but do not change its banks.
        } else if (address == 0x8000u && value == 6u) {
            if ((smd_wram_enabled && !no_prg_ram) || smd_seen != 15u) return -1;
            mmc_mode = 6u;
        } else if (address == 0x8001u && value < prg_size / 8192u) {
            if ((smd_wram_enabled && !no_prg_ram) || mmc_mode != 6u || smd_seen != 15u ||
                (smd_submapper <= 1u && smd_outer[0] != (value >> 4))) return -1;
            mmc_prg_bank = value;
            smd_seen = 0;
        } else return -1; // wrong window, WRAM enable, or other write
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 5) {
        if (address == 0x5100u && value == 3u) mmc5_prg_mode = value;
        else if (address == 0x5101u && value == 0u) mmc5_chr_mode = value;
        else if ((address == 0x5114u || address == 0x5115u) &&
                 mmc5_prg_mode == 3u && value >= 0x80u && value < 0xc0u)
            direct_prg[address - 0x5114u] = value & 0x7fu;
        else if (address == 0x5130u && value < 4u) mmc5_chr_upper = value;
        else if (address == 0x5127u && mmc5_chr_mode == 0u)
            direct_chr[0] = (mmc5_chr_upper << 8) | value;
        else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 153) {
        if (address >= 0x8000u && address <= 0x8003u && value < 2u)
            bandai153_outer[address & 3u] = value;
        else if (address == 0x8008u && value < 16u) ux_bank = value;
        else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 16 || mapper == 157 || mapper == 159) {
        unsigned regbase = mapper == 16 && bandai_submapper == 4u ? 0x6000u : 0x8000u;
        if (address == regbase + 8u && value < 16u) ux_bank = value;
        else if ((mapper == 16 || mapper == 159) && address == regbase) direct_chr[0] = value;
        else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 175) {
        if (address != 0xa000u || value >= 16u) return -1;
        ks175_pending = value;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 246) {
        if (address == 0x6000u && value < 64u) ce246_prg[0] = value;
        else if (address >= 0x6004u && address <= 0x6007u) ce246_chr[address & 3u] = value;
        else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 224) {
        if (address == 0xa001u && value == 0u) mk224_wram_disabled = true;
        else if (!mk224_wram_disabled) return -1;
        else if (address >= 0x5000u && address <= 0x5003u) mk224_regs[address & 3u] = value;
        else if (address == 0x8000u && (value == 2u || value == 6u)) mmc_mode = value;
        else if (address == 0x8001u && mmc_mode == 6u) mmc_prg_bank = value;
        else if (address == 0x8001u && mmc_mode == 2u) mmc_chr_bank = value;
        else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 331) {
        if (mapped_prg(address) != value) return -1;
        switch (address & 0xe000u) {
        case 0xa000u: ns331_regs[0] = value; break;
        case 0xc000u: ns331_regs[1] = value; break;
        case 0xe000u: if (value > 3u) return -1; ns331_ctrl = value; break;
        default: return -1;
        }
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 19 || mapper == 532) {
        if (address == 0xe000u && value < 32u) direct_prg[0] = value;
        else if (address == 0xe800u && value == 0xc0u) namco_chr_rom = true;
        else if (address >= 0x8000u && address <= 0xb800u &&
                 !(address & 0x7ffu) && namco_chr_rom)
            direct_chr[(address - 0x8000u) >> 11] = value;
        else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 28) {
        if (address == 0x5000u &&
            (value == 0u || value == 1u || value == 0x80u || value == 0x81u))
            action53_select = value;
        else if (address == 0x8000u && action53_select == 0x81u && value < 32u)
            ax_bank = value;
        else if (!(address == 0x8000u && action53_select != 0xffu &&
                   action53_select != 0x81u && value == 0u))
            return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 45) {
        if (address == 0x6001u) {
            cyclic_pointer = cyclic_writes = 0;
            for (unsigned &r : cyclic_reg) r = 0;
            cyclic_started = true;
        } else if (address == 0x6000u && cyclic_started && cyclic_writes < 4u &&
                   !(cyclic_reg[3] & 0x40u)) {
            cyclic_reg[cyclic_pointer] = value;
            cyclic_pointer = (cyclic_pointer + 1u) & 3u;
            ++cyclic_writes;
        } else if (address == 0xa001u && value == 0x80u) {}
        else if (address == 0x8000u && cyclic_writes == 4u &&
                 (value == 2u || value == 6u || value == 7u)) mmc_mode = value;
        else if (address == 0x8001u && cyclic_writes == 4u) {
            if (mmc_mode == 2u) mmc_chr_bank = value;
            else if (mmc_mode == 6u || mmc_mode == 7u) cyclic_prg[mmc_mode - 6u] = value;
            else return -1;
        } else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (family_outer(mapper)) {
        if (mapper == 196) {
            // Model actual wiring, not a permissive alias of $8001.
            if (address == 0x8000u && (value == 2u || value == 6u))
                mmc_mode = value;
            else if (address == (mmc196_submapper == 1u ? 0x8002u : 0x8004u)) {
                if (mmc_mode == 6u) mmc_prg_bank = value;
                else if (mmc_mode == 2u) mmc_chr_bank = value;
                else return -1;
            } else return -1;
            record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
            return 1;
        }
        if (mapper == 176 || mapper == 366) {
            if (address == 0xa001u && value == 0u) {
                if (mapper == 176) fk23c_initialized = true;
                else gn45_ram_disabled = true;
            } else if (mapper == 176 && fk23c_initialized) {
                if (address == 0x5ff3u && value == 0u) {}
                else if (address == 0x5ff0u && value == 1u) outer_reg[0] = value;
                else if (address == 0x5ff1u) outer_reg[1] = value & 0x7fu;
                else if (address == 0x5ff2u) outer_reg[2] = value;
                else if (outer_reg[0] == 1u && address == 0x8000u &&
                         (value == 2u || value == 6u)) mmc_mode = value;
                else if (address == 0x8001u && mmc_mode == 6u) mmc_prg_bank = value;
                else if (address == 0x8001u && mmc_mode == 2u) mmc_chr_bank = value;
                else return -1;
            } else if (mapper == 366 && gn45_ram_disabled) {
                if (address >= 0x6800u && address <= 0x6830u && !(address & 15u))
                    outer_reg[0] = address & 0x30u;
                else if (address == 0x8000u && (value == 2u || value == 6u))
                    mmc_mode = value;
                else if (address == 0x8001u && mmc_mode == 6u) mmc_prg_bank = value;
                else if (address == 0x8001u && mmc_mode == 2u) mmc_chr_bank = value;
                else return -1;
            } else return -1;
            record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
            return 1;
        }
        if (address == 0xa001u && (value & 0xf8u) == 0x80u) {
            outer_writable = true;
            if (mapper == 44) outer_reg[0] = value & 7u;
        } else if (address == 0x8000u && (value == 2u || value == 6u)) mmc_mode = value;
        else if (address == 0x8001u && mmc_mode == 6u) mmc_prg_bank = value;
        else if (address == 0x8001u && mmc_mode == 2u) mmc_chr_bank = value;
        else if ((mapper == 126 || mapper == 422 || mapper == 534) &&
                 outer_writable && address == 0x6803u && value == 0u) {}
        else if ((mapper == 126 || mapper == 422 || mapper == 534) &&
                 outer_writable && address == 0x6800u && value <= 0x20u)
            outer_reg[0] = value;
        else if (mapper == 315 && outer_writable && address == 0x6800u &&
                 !(value & ~10u) && (value & 6u) != 6u)
            outer_reg[0] = value;
        else if (mapper == 52 && outer_writable && address == 0x6000u && !(value & 0xc8u))
            outer_reg[0] = value;
        else if (mapper == 12 && address == 0x4132u) outer_reg[0] = value;
        else if (mapper == 37 && outer_writable && address == 0x6000u)
            outer_reg[0] = value & 7u;
        else if (mapper == 47 && outer_writable && address >= 0x6000u && address < 0x8000u)
            outer_reg[0] = value & 1u; // address is irrelevant
        else if (mapper == 49 && outer_writable &&
                 (address == 0x6000u || address == 0x6800u) && (value & 1u))
            outer_reg[0] = value;
        else if ((mapper == 115 || mapper == 248 || mapper == 134) &&
                 (address == 0x6000u || address == 0x6001u))
            outer_reg[address & 1u] = value;
        else if (mapper == 116 && address == 0x4100u && (value & 3u) == 1u)
            outer_reg[0] = value;
        else if (mapper == 351 && address >= 0x5000u && address <= 0x5002u)
            outer_reg[address & 3u] = value;
        else return -1;
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (family_address(mapper)) {
        // Deliberately model contention on these fixtures: a relocated
        // address or a nonmatching data value cannot pass this bus.
        if (address < 0x8000u || mapped_prg(address) != value) return -1;
        switch (mapper) {
        case 380:
            if ((address & 0x301u) != 0x201u) return -1;
            ux_bank = (address >> 2) & 31u;
            break;
        case 236:
            if (address < 0xc000u) {
                if (chr_size) cn_bank = address & 15u;
                else realtec_outer = address & 7u;
            } else {
                if ((address & 0x30u) != 0x30u) return -1;
                realtec_inner = address & 15u;
            }
            break;
        case 290:
            ntd03_nrom128 = (address & 0x80u) != 0;
            ntd03_prg = ((address >> 10) & 0x1eu) | ((address >> 6) & 1u);
            cn_bank = ((address >> 5) & 0x18u) | (address & 7u);
            break;
        case 286:
            if (address >= 0xa0f0u && address <= 0xa0ffu)
                mmc_prg_bank = address & 15u;
            else if (address >= 0x8000u && address <= 0x801fu)
                cn_bank = address & 31u;
            else return -1;
            break;
        case 261:
            if (address & 0x40u) return -1;
            ux_bank = ((address >> 6) & 14u) | ((address >> 5) & 1u);
            cn_bank = address & 15u;
            break;
        case 213:
            ax_bank = (address >> 1) & 3u;
            cn_bank = (address >> 3) & 7u;
            break;
        case 221:
            if ((address & 0xc000u) == 0x8000u) {
                if (address & 0x0102u) return -1;
                ntdec221_outer = (address & 0xfcu) >> 2;
            } else ntdec221_inner = address & 7u;
            break;
        case 288:
            ax_bank = (address >> 3) & 3u;
            cn_bank = address & 7u;
            break;
        case 58:
            if (address & 0x40u) return -1; // fixture only uses NROM-256
            ax_bank = (address & 7u) >> 1;
            cn_bank = (address >> 3) & 7u;
            break;
        case 61:
            if (!(address & 0x10u)) return -1;
            ux_bank = ((address & 15u) << 1) | ((address >> 5) & 1u);
            break;
        case 201:
            ax_bank = address & 3u;
            cn_bank = address & 7u;
            break;
        case 214:
            ux_bank = (address >> 2) & 3u;
            cn_bank = address & 3u;
            break;
        case 227:
            if ((address & ~0x178u) != 0x8083u) return -1;
            ax_bank = ((address >> 3) & 15u) | ((address >> 4) & 16u);
            break;
        case 235:
            if (address & 0x0f00u) return -1;
            ax_bank = address & 31u;
            break;
        case 225: case 255:
            // A12 selects 16K/32K mode, A14 is the shared high bit.
            ux_bank = ((address >> 6) & 63u) | ((address >> 8) & 64u);
            cn_bank = (address & 63u) | ((address >> 8) & 64u);
            break;
        case 242:
            if (address & 3u) return -1;
            ux_bank = ((address & 0x400u) ? 0u : 32u) | ((address >> 2) & 31u);
            break;
        case 174:
            if (address & 0x80u) return -1;
            ux_bank = (address >> 4) & 7u;
            cn_bank = (address >> 1) & 7u;
            break;
        case 63:
            if (address & 3u) return -1;
            ux_bank = (address & 0x3fcu) >> 2;
            break;
        case 229:
            ux_bank = cn_bank = address & 31u;
            break;
        case 200: case 212:
            ux_bank = cn_bank = address & 7u;
            break;
        case 202:
            if ((address & 9u) == 9u) return -1;
            ux_bank = cn_bank = (address >> 1) & 7u;
            break;
        default: return -1;
        }
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (family_low(mapper)) {
        switch (mapper) {
        case 446:
            if (address == 0x5002u && value == 0u) smd172_prg &= 255u;
            else if (address == 0x5001u && value < prg_size / 8192u) smd172_prg = value;
            else return -1; // Reject even single flash-window writes.
            break;
        case 43: {
            static const unsigned lut[8] = {4, 3, 5, 3, 6, 3, 7, 3};
            if (address == 0x4022u && value < 8u) fds43_bank = lut[value];
            else if (address == 0x4120u && value < 2u) fds43_swap = value != 0u;
            else return -1;
            break;
        }
        case 36:
            if (address == 0x4101u) txc36_invert = (value & 0x10u) != 0;
            else if (address == 0x4102u) txc36_stage = (value >> 4) & 3u;
            else if (address == 0x4103u) txc36_increment = (value & 0x10u) != 0;
            else if (address == 0x4100u) {
                if (txc36_increment) ++txc36_acc;
                else txc36_acc = txc36_stage ^ (txc36_invert ? 3u : 0u);
            } else if (address == 0x4200u) cn_bank = value & 15u;
            else if (address >= 0x8000u && mapped_prg(address) == value)
                ax_bank = txc36_acc & 3u;
            else return -1;
            break;
        case 91:
            if (address == 0x8000u && mapped_prg(address) == value) {}
            else if (address == 0x7000u && value < 16u) jy91_prg = value;
            else if (address == 0x6000u) jy91_chr = value;
            else return -1;
            break;
        case 41:
            if (address >= 0x6000u && address <= 0x67ffu && !value) {
                ax_bank = address & 7u;
                cn_bank = (cn_bank & 3u) | ((address >> 1) & 12u);
            } else if (address >= 0x8000u && ax_bank >= 4u && value < 4u &&
                       mapped_prg(address) == value) {
                cn_bank = (cn_bank & 12u) | value;
            } else return -1;
            break;
        case 162: case 163:
            if (address == 0x5300u && value == (mapper == 162 ? 7u : 4u))
                asic162_mode = value;
            else if (address == 0x5200u && asic162_mode && value < 4u)
                asic162_outer = value;
            else if (address == 0x5000u && asic162_mode && value < 16u)
                asic162_inner = value;
            else return -1;
            break;
        case 178:
            if (address == 0x4800u && !value) {}
            else if (address == 0x4802u && value < 8u) fs305_outer = value;
            else if (address == 0x4801u && value < 8u && !(value & 1u)) fs305_inner = value;
            else return -1;
            break;
        case 46:
            if (address == 0x6000u) cd46_outer = value;
            else if (address >= 0x8000u && mapped_prg(address) == value) cd46_inner = value;
            else return -1;
            break;
        case 114: case 182:
            if (mapper == 114 && address == 0x6000u && value == 0u) {}
            else if (mapper == 114 && address == 0x6001u && value < 2u) scrambled_chr_outer = value;
            else if (address == 0xa000u && (value == 4u || value == 6u))
                scrambled_select = value;
            else if (address == 0xc000u && scrambled_select == 4u) {
                mmc_prg_bank = value;
                scrambled_select = 0xffu;
            } else if (address == 0xc000u && scrambled_select == 6u) {
                mmc_chr_bank = value;
                scrambled_select = 0xffu;
            } else return -1;
            break;
        case 312:
            if (address != 0x6000u || value >= 8u) return -1;
            ux_bank = value;
            break;
        case 319:
            if (address == 0x6004u && (value & 0xe7u) == 0x40u)
                ax_bank = (value >> 3) & 3u;
            else if (address == 0x6000u && !(value & 15u))
                cn_bank = value >> 4;
            else return -1;
            break;
        case 470:
            if (address == 0x5000u && value < 4u) aorom470_outer = value;
            else if (address >= 0x8000u && value < 8u && mapped_prg(address) == value)
                ax_bank = value;
            else return -1;
            break;
        case 189:
            if (address == 0x4132u) ax_bank = (value | (value >> 4)) & 7u;
            else if (address == 0x8000u && value == 2u) mmc_mode = value;
            else if (address == 0x8001u && mmc_mode == 2u) mmc_chr_bank = value;
            else return -1;
            break;
        case 50:
            if (address != 0x4022u || value >= 16u) return -1;
            direct_prg[0] = (value & 8u) | ((value & 1u) << 2) | ((value & 6u) >> 1);
            break;
        case 120:
            if (address != 0x41ffu || value >= 8u) return -1;
            direct_prg[0] = value;
            break;
        case 125:
            if (address != 0x6000u || value >= 16u) return -1;
            direct_prg[0] = value;
            break;
        case 31:
            if (address < 0x5ff8u || address > 0x5fffu) return -1;
            nsf_banks[address & 7u] = value;
            break;
        case 38:
            if (address != 0x7000u || value >= 16u) return -1;
            ax_bank = value & 3u;
            cn_bank = (value >> 2) & 3u;
            break;
        case 86:
            if (address != 0x6000u || (value & ~0x73u)) return -1;
            ax_bank = (value >> 4) & 3u;
            cn_bank = (value & 3u) | ((value & 0x40u) >> 4);
            break;
        case 80: case 82: case 207: case 552:
            if (address == 0x7efau) {
                if (mapper == 552) {
                    if (value >= 64u) return -1;
                    direct_prg[0] = ((value & 32u) >> 5) | ((value & 16u) >> 3) |
                        ((value & 8u) >> 1) | ((value & 4u) << 1) |
                        ((value & 2u) << 3) | ((value & 1u) << 5);
                } else if (mapper == 82) {
                    if (value & 3u || value >= 64u) return -1;
                    direct_prg[0] = value >> 2;
                } else {
                    if (value >= 32u) return -1;
                    direct_prg[0] = value;
                }
            } else if (address == 0x7ef6u && value == 0u) {
                // In 207 this register is ignored; in 82 it also sets mode.
            } else if ((address == 0x7ef0u || address == 0x7ef1u) &&
                       !(value & 1u) && (mapper != 207 || value < 128u))
                direct_chr[address - 0x7ef0u] = value;
            else return -1;
            break;
        case 79: case 146:
            if (address != 0x4100u || value >= 16u) return -1;
            ax_bank = (value >> 3) & 1u;
            cn_bank = value & 7u;
            break;
        case 113:
            if (address != 0x4100u || (value & 0x80u)) return -1;
            ax_bank = (value >> 3) & 7u;
            cn_bank = (value & 7u) | ((value >> 3) & 8u);
            break;
        case 111:
            if (address != 0x5000u || value >= 16u) return -1;
            ax_bank = value & 15u;
            break;
        case 240:
            if (address != 0x5fffu || value >= 64u) return -1;
            ax_bank = value >> 4;
            cn_bank = value & 15u;
            break;
        case 87:
            if (address != 0x6000u || value >= 4u) return -1;
            cn_bank = ((value & 1u) << 1) | ((value & 2u) >> 1);
            break;
        case 184:
            if (address != 0x6000u || value >= 8u) return -1;
            cn_bank = value & 7u;
            break;
        case 140:
            if (address != 0x6000u || value >= 64u) return -1;
            ax_bank = (value >> 4) & 3u;
            cn_bank = value & 15u;
            break;
        default: return -1;
        }
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 62 || mapper == 519) {
        if (address < 0x8000u) return -1;
        if (mapper == 62) {
            if ((address & 0x20u) || value > 3u) return -1;
            ax_bank = (((address >> 8) & 63u) | (address & 64u)) >> 1;
            cn_bank = ((address & 31u) << 2) | (value & 3u);
        } else {
            if ((address & 0x01c0u) || value >= 16u) return -1;
            ax_bank = (address & 6u) >> 1;
            cn_bank = value & 15u;
        }
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    if (mapper == 228) {
        if (address < 0x8000u || (address & 0x20u)) return -1;
        unsigned chip = (address >> 11) & 3u;
        if (chip == 2u || (prg_size == 256u * 1024u && chip)) return -1;
        unsigned physical = chip == 3u ? 2u : chip;
        ax_bank = physical * 16u + ((address >> 7) & 15u);
        cn_bank = ((address & 15u) << 2) | (value & 3u);
        record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
        return 1;
    }
    // Fail on any bus-conflicting write. Sanni's unsupported fallback
    // deliberately has no equivalent in the production mapper adapter.
    if ((mapper == 2 || mapper == 3 || mapper == 7 || mapper == 11 || mapper == 66 || mapper == 71 || family_latch(mapper)) && mapped_prg(address) != value)
        return -1;
    record_log("RETRODE_MOCK_NES_WRITELOG", address, value, mode);
    if (mapper == 1 || mapper == 155 || mapper == 105) {
        if (mapper == 105 && (address != 0x8000u && address != 0xa000u && address != 0xe000u)) return -1;
        if (value & 0x80u) {
            mmc1_shift = mmc1_bits = 0;
        } else {
            mmc1_shift |= (value & 1u) << mmc1_bits;
            if (++mmc1_bits == 5u) {
                if (address >= 0xe000u) mmc1_bank = mmc1_shift & 15u;
                else if (address >= 0xa000u && address < 0xc000u) {
                    mmc1_chr = mmc1_shift & 31u;
                    if (mapper == 105) {
                        if (nwc_init == 0u && !(mmc1_chr & 16u)) nwc_init = 1u;
                        else if (nwc_init == 1u && (mmc1_chr & 16u)) nwc_init = 2u;
                    }
                }
                else if (address == 0x8000u)
                    mmc1_ctrl = mmc1_shift & 31u;
                else return -1;
                mmc1_shift = mmc1_bits = 0;
            }
        }
    }
    else if (mapper == 2 || mapper == 71) ux_bank = value;
    else if (mapper == 3) cn_bank = value;
    else if (family_latch(mapper)) {
        if (mapper == 93) {
            if (!(value & 1u)) return -1;
            ux_bank = (value >> 4) & 7u;
        } else if (mapper == 144) {
            ax_bank = (value | (mapped_prg(address) & 1u)) & 3u;
            cn_bank = value >> 4;
        } else if (mapper == 72 || mapper == 92) {
            if ((value & 0x30u) || (value & 0xc0u) == 0xc0u) return -1;
            if (!(jaleco_prev & 0x80u) && (value & 0x80u))
                ux_bank = value & (mapper == 72 ? 7u : 15u);
            if (!(jaleco_prev & 0x40u) && (value & 0x40u))
                cn_bank = value & 15u;
            jaleco_prev = value;
        } else if (mapper == 232) {
            if (address < 0xc000u) {
                if (value & ~24u) return -1;
                quattro_outer = (value >> 3) & 3u;
            } else {
                if (value >= 4u) return -1;
                quattro_inner = value;
            }
        } else if (mapper == 15) {
            if ((address & 3u) || (value & 1u)) return -1;
            ax_bank = (value & 63u) >> 1;
        } else if (mapper == 77) { ax_bank = value & 15u; cn_bank = value >> 4; }
        else if (mapper == 107) { ax_bank = value >> 1; cn_bank = value & 7u; }
        else if (mapper == 203) { ux_bank = value >> 2; cn_bank = value & 3u; }
        else if (mapper == 148) {
            ax_bank = value >> 3;
            cn_bank = value & 7u;
        } else if (mapper == 30) {
            if (address < 0xc000u || value >= 32u) return -1;
            ux_bank = value;
        } else if (mapper == 94) {
            if (address < 0xc000u || value > 28u || (value & 3u)) return -1;
            ux_bank = value >> 2;
        } else if (mapper == 78) {
            ux_bank = value & 7u;
            cn_bank = value >> 4;
        } else if (mapper == 180) ux_bank = value & 7u;
        else if (mapper == 34 || mapper == 96) ax_bank = value & 3u;
        else if (mapper == 39) ax_bank = value & 31u;
        else if (mapper == 241) ax_bank = value & 15u;
        else {
            ux_bank = (value >> 4) & 7u;
            cn_bank = mapper == 89 ? ((value & 7u) | ((value & 0x80u) >> 4)) : value & 15u;
        }
    }
    else if (family_direct(mapper)) {
        switch (mapper) {
        case 185: {
            const char *sub = std::getenv("RETRODE_MOCK_NES_SUBMAPPER");
            cn185_enable = sub ? static_cast<unsigned>(std::atoi(sub)) - 4u : 0u;
            if (address < 0x8000u || mapped_prg(address) != value || cn185_enable > 3u) return -1;
            cn185_selected = (value & 3u) == cn185_enable;
            break;
        }
        case 399:
            if (address != 0xe001u || value >= 8u) return -1;
            ax_bank = value;
            break;
        case 104:
            if (mapped_prg(address) != value) return -1;
            if (address < 0xc000u && value < 5u) pegasus_outer = value;
            else if (address >= 0xc000u && value < 16u) pegasus_inner = value;
            else return -1;
            break;
        case 122:
            if (address < 0x8000u || (address & 1u) || value >= 8u || mapped_prg(address) != value) return -1;
            cn_bank = value;
            break;
        case 142:
            if (address == 0xe000u && value == 1u) kaiser_selected = value;
            else if (address == 0xf000u && kaiser_selected == 1u && value < 16u)
                direct_prg[0] = value;
            else return -1;
            break;
        case 272:
            if (address == 0x8000u && value < 16u) direct_prg[0] = value;
            else if (address == 0xb000u && value < 16u)
                direct_chr[0] = (direct_chr[0] & 240u) | value;
            else if (address == 0xb001u && value < 8u)
                direct_chr[0] = (direct_chr[0] & 15u) | (value << 4);
            else return -1;
            break;
        case 396:
            if (mapped_prg(address) != value) return -1;
            if ((address & 0xe000u) == 0xa000u && value < 2u) multicart396_outer = value;
            else if ((address & 0xe000u) == 0x8000u && value < 8u) multicart396_inner = value;
            else return -1;
            break;
        case 97:
            if (address != 0x8000u || value >= 16u) return -1;
            ux_bank = value;
            break;
        case 40:
            if (address != 0xffffu || value >= 8u) return -1;
            direct_prg[0] = value;
            break;
        case 18:
            if (address >= 0x8000u && address <= 0x8003u && value < 16u) {
                unsigned reg = (address - 0x8000u) >> 1;
                if (address & 1u) direct_prg[reg] = (direct_prg[reg] & 15u) | (value << 4);
                else direct_prg[reg] = (direct_prg[reg] & 240u) | value;
            } else if (address == 0xa000u && value < 16u)
                direct_chr[0] = (direct_chr[0] & 240u) | value;
            else if (address == 0xa001u && value < 16u)
                direct_chr[0] = (direct_chr[0] & 15u) | (value << 4);
            else return -1;
            break;
        case 56:
            if (address == 0xe000u && value == 1u) kaiser_selected = value;
            else if (address == 0xf000u && kaiser_selected == 1u && value < 32u)
                direct_prg[0] = (value & 15u) | (value & 16u);
            else if (address == 0xfc00u && value < 128u) {
                direct_chr[0] = value;
                if (kaiser_selected == 1u)
                    direct_prg[0] = (direct_prg[0] & 16u) | (value & 15u);
            } else return -1;
            break;
        case 177:
            if (address != 0x8000u || value >= 32u) return -1;
            ax_bank = value & 31u;
            break;
        case 27:
            if (address == 0xa000u && value < 4u) direct_prg[1] = value;
            else if (address == 0xb000u && value < 16u)
                direct_chr[0] = (direct_chr[0] & 240u) | value;
            else if (address == 0xb001u && value == 0u)
                direct_chr[0] &= 15u;
            else return -1;
            break;
        case 168:
            if (address != 0x8000u || (value & 63u)) return -1;
            ux_bank = value >> 6;
            break;
        case 35: case 90: case 209: case 211:
            if (address == 0xd000u && value == 2u) {}
            else if (address == 0xd003u && value == 0x20u) {}
            else if (address == 0x8000u && value < 64u) direct_prg[0] = value;
            else if (address == 0x9000u && value < 64u) direct_chr[0] = value;
            else return -1;
            break;
        case 23:
            if (address == 0x8000u && value < 16u) direct_prg[0] = value;
            else if (vrc23_submapper != 3u && value == 0u &&
                     address == (vrc23_submapper == 2u ? 0x9008u : 0x9002u))
                vrc23_swapped = false;
            else if (address == 0xb000u && value < 16u)
                direct_chr[0] = (direct_chr[0] & 240u) | value;
            else if (address == (vrc23_submapper == 2u ? 0xb004u : 0xb001u) && value < 8u)
                direct_chr[0] = (direct_chr[0] & 15u) | (value << 4);
            else return -1;
            break;
        case 42:
            if (address == 0xe000u && value < 12u) direct_prg[0] = value;
            else if (address == 0x8000u && value < 16u) cn_bank = value;
            else return -1;
            break;
        case 67:
            if (address != 0x8800u || value >= 64u) return -1;
            direct_chr[0] = value;
            break;
        case 75:
            if (address == 0x8000u && value < 16u) direct_prg[0] = value;
            else if (address == 0x9000u && (value == 0u || value == 2u))
                direct_chr[0] = (direct_chr[0] & 15u) | ((value & 2u) << 3);
            else return -1;
            break;
        case 73:
            if (address != 0xf000u || value >= 8u) return -1;
            direct_prg[0] = value;
            break;
        case 21:
            if (address == 0xa000u && value < 32u) direct_prg[1] = value;
            else if (address == 0xb000u && value < 16u)
                direct_chr[0] = (direct_chr[0] & 240u) | value;
            else if (address == 0xb002u && value < 8u)
                direct_chr[0] = (direct_chr[0] & 15u) | (value << 4);
            else return -1;
            break;
        case 25:
            if (address == (vrc25_submapper == 1u ? 0x9001u : 0x9004u) && value == 0u) {}
            else if (address == 0x8000u && value < 32u) direct_prg[0] = value;
            else if (address == 0xb000u && value < 16u)
                direct_chr[0] = (direct_chr[0] & 240u) | value;
            else if (address == (vrc25_submapper == 1u ? 0xb002u : 0xb008u) && value < 16u)
                direct_chr[0] = (direct_chr[0] & 15u) | (value << 4);
            else return -1;
            break;
        case 85:
            if (address == 0x8000u && value < 32u) direct_prg[0] = value;
            else if (address >= 0xa000u && address <= 0xd008u &&
                     ((address & 0xfffu) == 0u || (address & 0xfffu) == 8u))
                direct_chr[((address - 0xa000u) >> 12) * 2u + ((address & 8u) >> 3)] = value;
            else return -1;
            break;
        case 210:
            if (address == 0xe000u && value < 32u) direct_prg[0] = value;
            else if (address == 0xe800u && value < 32u) direct_prg[1] = value;
            else if (address == 0x8000u) direct_chr[0] = value;
            else return -1;
            break;
        case 22:
            if (address == 0x8000u && value < 16u) direct_prg[0] = value;
            else if (address == 0xb000u && value < 16u)
                direct_chr[0] = (direct_chr[0] & 0x78u) | (value >> 1);
            else if (address == 0xb002u && value < 16u)
                direct_chr[0] = (direct_chr[0] & 7u) | (value << 3);
            else return -1;
            break;
        case 24: case 26:
            if (address == 0x8000u && value < 16u) direct_prg[0] = value;
            else if (address == 0xb003u && value == 0u) {}
            else if (address == 0xd000u) direct_chr[0] = value;
            else return -1;
            break;
        case 32:
            if (address == 0x9000u && value == 1u) {}
            else if (address == 0xa000u && value < 32u) direct_prg[1] = value;
            else if (address == 0xb000u) direct_chr[0] = value;
            else return -1;
            break;
        case 33: case 48:
            if (address == 0x8000u && value < 32u) direct_prg[0] = value;
            else if (address == 0x8001u && value < 32u) direct_prg[1] = value;
            else if (address == 0x8002u) direct_chr[0] = value;
            else return -1;
            break;
        case 65: case 117:
            if (address == 0x8000u && value < 32u) direct_prg[0] = value;
            else if (address == (mapper == 65 ? 0xb000u : 0xa000u)) direct_chr[0] = value;
            else return -1;
            break;
        case 68:
            if (address == 0xf000u && value < 8u) direct_prg[0] = value;
            else if (address >= 0x8000u && address <= 0xb000u && !(address & 0xfffu))
                direct_chr[(address - 0x8000u) >> 12] = value;
            else return -1;
            break;
        case 112:
            if (address == 0x8000u && (value == 0u || value == 6u)) mmc_mode = value;
            else if (address == 0xa000u && mmc_mode == 0u && value < 32u)
                direct_prg[0] = value;
            else if (address == 0xa000u && mmc_mode == 6u) direct_chr[0] = value;
            else return -1;
            break;
        default: return -1;
        }
    }
    else if (mapper == 9 || mapper == 10) {
        if (address == 0xa000u && value < 16u) mmc_prg_bank = value;
        else if (address == 0xb000u && value < 32u) family_chr[0] = value;
        else if (address == 0xc000u && value < 32u) family_chr[1] = value;
        else return -1;
    } else if (mapper == 69) {
        if (address == 0x8000u && (value == 0 || value == 8 || value == 9))
            mmc_mode = value;
        else if (address == 0xa000u) {
            if (mmc_mode == 0) family_chr[0] = value;
            else if (mmc_mode == 9 && value < 32u) mmc_prg_bank = value;
            else if (mmc_mode != 8 || value != 0) return -1;
        } else return -1;
    } else if (mapper == 245) {
        if (address == 0x8000u && (value == 0u || value == 1u || value == 6u))
            mmc_mode = value;
        else if (address == 0x8001u && mmc_mode <= 1u && (value == 0u || value == 2u))
            family_chr[mmc_mode] = value;
        else if (address == 0x8001u && mmc_mode == 6u && value < 64u && family_chr[0] == family_chr[1])
            mmc_prg_bank = value;
        else return -1;
    } else if (family_mmc3(mapper)) {
        if (mapper == 195 && address == 0xa001u && value == 0u) {
            fs303_wram_disabled = true;
            return 1;
        }
        if (mapper == 195 && !fs303_wram_disabled) return -1;
        if (mapper == 165 && address == 0xa001u && value == 0u) {
            wx165_wram_disabled = true;
            return 1;
        }
        if (mapper == 165 && !wx165_wram_disabled) return -1;
        if (address == 0x8000u && (value == 0 || value == 2 || value == 3 || value == 6 || (mapper == 165 && value == 4)))
            mmc_mode = value;
        else if (address == 0x8001u) {
            if (mmc_mode == 6) mmc_prg_bank = value;
            else if (mmc_mode == 0 || mmc_mode == 2 || mmc_mode == 3 || (mapper == 165 && mmc_mode == 4)) {
                if (mapper == 119 && value >= 64u) return -1;
                family_chr[mmc_mode] = value;
            } else return -1;
        } else return -1;
    }
    else if (mapper == 4 || mapper == 206) {
        if (address == 0x8000u) mmc_mode = value & 7u;
        else if (address == 0x8001u) {
            if (mmc_mode == 6) mmc_prg_bank = value;
            if (mmc_mode == 2) mmc_chr_bank = value;
        } else return -1;
    } else if (mapper == 7) ax_bank = value & 7u;
    else if (mapper == 11) { ax_bank = value & 3u; cn_bank = value >> 4; }
    else if (mapper == 66) { ax_bank = (value >> 4) & 3u; cn_bank = value & 3u; }
    else return -1;
    return 1;
}
extern "C" int nes_soft_reset(void)
{
    init();
    if (mapper != 60 && mapper != 233) return -1;
    if (std::getenv("RETRODE_MOCK_NES_RESET_UNAVAILABLE")) return -1;
    ++reset_calls;
    if (!std::getenv("RETRODE_MOCK_NES_RESET_STUCK"))
        reset_bank = (reset_bank + 1u) % (mapper == 60 ? prg_size / 16384u : 2u);
    ax_bank = 0;
    record_log("RETRODE_MOCK_NES_RESETLOG", reset_calls, reset_bank, 0);
    return 0;
}
extern "C" int nes_close(void) { return 0; }
extern "C" int md_read(std::uint32_t, void *, std::uint32_t, int) { return -1; }
extern "C" int snes_read(std::uint8_t, std::uint16_t, void *, std::uint16_t, int) { return -1; }
