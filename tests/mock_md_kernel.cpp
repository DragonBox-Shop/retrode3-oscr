// Synthetic Retrode3 MD kernel ABI for the original upstream C++ word reader.
// Save memory is synthetic only; no real hardware access. Ordinary SRAM and FRAM
// latches are modeled separately, with optional trace and injected errors.
#include "retrode3-lib.h"
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <cstdio>

namespace {
unsigned char rom[4194304];
unsigned char sram[65536];
bool wrote_sram = false;
unsigned rom_size = 524288;
bool initialized = false;
bool fram_active = false;
bool fram_fixture = false;
bool sram_active = false;
void trace(const char *line) {
    const char *path = std::getenv("RETRODE_MOCK_MD_TRACE");
    if (path) { std::FILE *f = std::fopen(path, "a"); if (f) { std::fprintf(f, "%s\n", line); std::fclose(f); } }
}
void init()
{
    if (initialized) return;
    initialized = true;
    for (unsigned i = 0; i < sizeof(rom); ++i)
        rom[i] = static_cast<unsigned char>((i * 7u + (i >> 8)) & 255u);
    for (unsigned i = 0; i < sizeof(sram); ++i)
        sram[i] = static_cast<unsigned char>((i * 13u + (i >> 8) + 0x31u) & 255u);
    std::memcpy(rom + 0x100, "SEGA", 4);
    std::memset(rom + 0x150, ' ', 48);
    std::memcpy(rom + 0x150, "MOCK MEGADRIVE CART", 19);
    std::memcpy(rom + 0x180, "GM MOCK0001-00", 14);
    std::memcpy(rom + 0x1f0, "JUE", 3);
    rom[0x18e] = 0x12; rom[0x18f] = 0x34;
    rom[0x1a4] = 0; rom[0x1a5] = 0x07; rom[0x1a6] = 0xff; rom[0x1a7] = 0xff;
    const char *save = std::getenv("RETRODE_MOCK_MD_SAVE");
    if (save) {
        unsigned char *p=rom+0x1b0;
        p[0]='R';p[1]='A';
        fram_fixture = std::strcmp(save,"fram")==0 || std::strcmp(save,"fram-unknown")==0;
        const unsigned kind = std::strcmp(save,"both")==0 ? 0xe020u :
                              std::strcmp(save,"eeprom")==0 ? 0xf840u : 0xf820u;
        p[2]=static_cast<unsigned char>(kind>>8);
        p[3]=static_cast<unsigned char>(kind);
        std::uint32_t start=std::strcmp(save,"even")==0 ||
                            std::strcmp(save,"both")==0 ? 0x200000u : 0x200001u;
        const std::uint32_t end=fram_fixture ? 0x2003ffu :
                                std::strcmp(save,"both")==0 ? 0x20ffffu :
                                std::strcmp(save,"even")==0 ? 0x203ffeu : 0x203fffu;
        if (std::strcmp(save,"invalid")==0) start=0x300001u;
        for(unsigned i=0;i<4;++i) {
            p[4+i]=static_cast<unsigned char>(start>>(24-8*i));
            p[8+i]=static_cast<unsigned char>(end>>(24-8*i));
        }
    }
    const char *mib = std::getenv("RETRODE_MOCK_MD_ROM_MIB");
    if (mib && !fram_fixture &&
        (std::strcmp(mib,"2")==0 || std::strcmp(mib,"3")==0 || std::strcmp(mib,"4")==0)) {
        rom_size = static_cast<unsigned>(mib[0] - '0') * 0x100000u;
        rom[0x1a5] = static_cast<unsigned char>((rom_size - 1u) >> 16);
    }
    if (fram_fixture) {
        rom_size = 0x200000u;
        rom[0x1a5] = 0x1f;
        std::memset(rom + 0x150, ' ', 48);
        std::memcpy(rom + 0x150, "SONIC THE HEDGEHOG 3", 20);
        std::memcpy(rom + 0x180, "GM MK-1079 -00", 14);
        // Patch only the four final fixture bytes to exercise the exact
        // production identity check without distributing any game ROM.
        if (std::strcmp(save,"fram")==0) {
            const unsigned char patch[4] = { 0x8b, 0xc5, 0x7e, 0x77 };
            std::memcpy(rom + rom_size - 4, patch, 4);
        }
    }
    char const *bad = std::getenv("RETRODE_MOCK_MD_BAD");
    if (bad && std::strcmp(bad, "header") == 0) rom[0x100] = 'X';
    if (bad && std::strcmp(bad, "32x") == 0)
        std::memcpy(rom + 0x104, " 32X", 4);
    if (bad && std::strcmp(bad, "size") == 0)
        rom[0x1a5] = 0x70;
    if (bad && std::strcmp(bad, "svp") == 0)
        std::memcpy(rom + 0x180, "GM MK-1229 ", 11);
    if (bad && std::strcmp(bad, "lockon") == 0)
        std::memcpy(rom + 0x180, "GM MK-1563 -00", 14);
}
}

extern "C" int md_read(std::uint32_t addr, void *buffer, std::uint32_t count, int mode)
{
    init();
    if (mode == MD_MODE_ENSRAM && count == 1) {
        *static_cast<unsigned char *>(buffer) = fram_active ? 1u : 0u;
        return 1;
    }
    if (mode == MD_MODE_SRAM_LATCH && addr == 0 && count == 1) {
        if (std::getenv("RETRODE_MOCK_MD_NO_SRAM_LATCH")) return -1;
        *static_cast<unsigned char *>(buffer) = sram_active ? 1u : 0u;
        return 1;
    }
    if (mode != MD_MODE_P10 && mode != MD_MODE_ROM) return -1;
    if (sram_active && mode != MD_MODE_P10) return -1;
    // Small cartridges expose SRAM directly; large cartridges need the latch.
    // Before enabling a large cartridge, the overlapping window is ROM.
    if (addr >= 0x200000u && addr < 0x210000u &&
        (fram_fixture || rom_size <= 0x200000u ||
         (sram_active && !std::getenv("RETRODE_MOCK_MD_LATCH_IGNORED")))) {
        const char *save = std::getenv("RETRODE_MOCK_MD_SAVE");
        if (!save || (fram_fixture && (!fram_active || mode != MD_MODE_P10))) return -1;
        if (std::getenv("RETRODE_MOCK_MD_SAVE_FAIL")) return -1;
        if (count > 0x210000u - addr) return -1;
        unsigned char *p = static_cast<unsigned char *>(buffer);
        for (unsigned i = 0; i < count; ++i) {
            const unsigned offset = addr + i - 0x200000u;
            p[i] = sram[offset];
        }
        return static_cast<int>(count);
    }
    if (fram_active || addr > rom_size || count > rom_size - addr) return -1;
    std::memcpy(buffer, rom + addr, count);
    return static_cast<int>(count);
}
extern "C" int md_enablefram(int enable)
{
    init();
    if (!fram_fixture || (enable != 0 && enable != 1)) return -1;
    trace(enable ? "fram-enable" : "fram-disable");
    fram_active = enable != 0;
    return 1;
}
extern "C" int md_write(std::uint32_t addr, void *buffer, std::uint32_t count, int mode)
{
    init();
    if (mode == MD_MODE_SRAM_WRITE) {
        if (!sram_active || fram_active || fram_fixture || addr < 0x200000u ||
            addr >= 0x210000u || (count != 1 && count != 2) ||
            (count == 2 && (addr & 1u)) || count > 0x210000u - addr)
            return -1;
        const char *kind = std::getenv("RETRODE_MOCK_MD_SAVE");
        if (!kind || (std::strcmp(kind,"odd")==0 && (count != 1 || !(addr & 1u))) ||
            (std::strcmp(kind,"even")==0 && (count != 1 || (addr & 1u))) ||
            (std::strcmp(kind,"both")==0 && count != 2)) return -1;
        if (!wrote_sram) {
            const char *backup = std::getenv("RETRODE_MOCK_MD_REQUIRE_BACKUP");
            if (backup) {
                std::FILE *f = std::fopen(backup, "rb");
                if (!f) return -1;
                std::fclose(f);
            }
            trace("sram-write");
            wrote_sram = true;
        }
        if (std::getenv("RETRODE_MOCK_MD_WRITE_FAIL")) { errno = EPERM; return -1; }
        if (!std::getenv("RETRODE_MOCK_MD_WRITE_IGNORED"))
            std::memcpy(sram + addr - 0x200000u, buffer, count);
        return static_cast<int>(count);
    }
    if (mode != MD_MODE_SRAM_LATCH || addr != 0xa130f1u || count != 1 ||
        fram_fixture || fram_active || std::getenv("RETRODE_MOCK_MD_NO_SRAM_LATCH"))
        return -1;
    const unsigned char value = *static_cast<unsigned char *>(buffer);
    if (value > 1u) return -1;
    trace(value ? "sram-enable" : "sram-disable");
    sram_active = value != 0;
    if (value && std::getenv("RETRODE_MOCK_MD_LATCH_FAIL")) return -1;
    return 1;
}
extern "C" int md_close(void) { return 0; }
extern "C" int nes_read(std::uint16_t, void *, std::uint16_t, int) { return -1; }
extern "C" int snes_read(std::uint8_t, std::uint16_t, void *, std::uint16_t, int) { return -1; }
