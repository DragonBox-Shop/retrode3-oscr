#pragma once
#include <stdint.h>
#include "retrode3/core_operations_v1.h"

// Partial host interface for ORIGINAL OSCR C++ MegaDrive.cpp.
// The generated writer uses an injected word callback; no hardware authority.
namespace OSCR {
namespace RetroDe3 {
// The OSCR core passes word addresses, the existing Linux md_read ABI
// expects byte addresses. The HAL also returns an MSB-first word.
uint16_t readWord(uint32_t word_address);
}
namespace Cores { namespace MegaDrive {
uint16_t readWord(uint32_t word_address);
uint8_t copyToRomName(char *output, uint8_t const *input, uint8_t length);
// Generated first read pass. Caller must establish safe SRAM mapping first.
// This helper performs reads only and is not an authorization to access SRAM.
void readPackedSram(uint32_t word_base, uint32_t word_count, uint8_t save_type,
                    const retrode3_host_io_v1 *io);
// save_type identifies the active byte lane(s); word address is upstream units.
typedef int (*SaveWordWriteFn)(void *context, uint32_t address, uint16_t data, uint8_t save_type);
void writePackedSram(uint32_t word_base, uint32_t word_count, uint8_t save_type,
                     const uint8_t *input, size_t size, void *context,
                     SaveWordWriteFn writeWord, retrode3_core_cancel_v1_fn cancelled);
}}
}
