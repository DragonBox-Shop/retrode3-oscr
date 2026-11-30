#!/usr/bin/env python3
"""Extract the pinned OSCR MegaDrive readWord and ROM-name helper for Linux.

Only the AVR register-level readWord body is replaced by the typed kernel
HAL. Original source signatures and copyToRomName implementation are retained.
The generated packed save writer is callback-only; no live write authorization here.
"""
import argparse
import io
import os
import re
import sys

WORD_START = "  uint16_t readWord(uint32_t myAddress)\n"
WORD_END = "  void writeFlash(uint32_t myAddress, uint16_t myData)\n"
COPY_START = "  uint8_t copyToRomName(char* output, uint8_t const * input, uint8_t length)\n"
COPY_END = "  void getCartInfo()\n"

# Exact AVR bus semantics of upstream e5a0832, with only comments/whitespace
# removed for comparison. Any control/timing change must be reviewed.
EXPECTED_WORD = """uint16_t readWord(uint32_t myAddress)
{
PORTF = myAddress & 0xFF;
PORTK = (myAddress >> 8) & 0xFF;
PORTL = (myAddress >> 16) & 0xFF;
NOP;
PORTH &= ~(1 << 3);
PORTH &= ~(1 << 6);
PORTJ &= ~(1 << 1);
PORTG &= ~(1 << 5);
pulse_clock(10);
NOP; NOP; NOP; NOP; NOP; NOP;
uint16_t tempWord = ((PINA & 0xFF) << 8) | (PINC & 0xFF);
PORTH |= (1 << 3);
PORTH |= (1 << 6);
PORTJ |= (1 << 1);
PORTG |= (1 << 5);
pulse_clock(10);
NOP; NOP; NOP; NOP; NOP; NOP;
return tempWord;
}"""


EXPECTED_HELPER = """uint8_t copyToRomName(char* output, uint8_t const * input, uint8_t length)
{
uint8_t myLength = 0;
for (uint8_t i = 0; i < 48; i++)
{
if (((input[i] >= '0' && input[i] <= '9') || (input[i] >= 'A' && input[i] <= 'z')) && myLength < length)
{
output[myLength++] = input[i];
}
}
return myLength;
}"""


# Exact first read pass of pinned readSram(). Storage/padding/verification
# belong to the Linux host, not the AVR SD card layer. Compare before adapting.
EXPECTED_SRAM_LOOP = """    for (uint32_t currBuffer = sramBase; currBuffer < sramBase + sramSize; currBuffer += 256)
    {
      for (uint16_t currWord = 0; currWord < 256; currWord++)
      {
        uint16_t myWord = readWord(currBuffer + currWord);

        if (saveType == 2)
        {
          // Only use the upper byte
          if (segaSram16bit > 0)
          {
            OSCR::Storage::Shared::buffer[(currWord * 2) + 0] = ((myWord >> 8) & 0xFF);
            OSCR::Storage::Shared::buffer[(currWord * 2) + 1] = ((myWord >> 8) & 0xFF);
          }
          else
          {
            OSCR::Storage::Shared::buffer[currWord] = ((myWord >> 8) & 0xFF);
          }
        }
        else if (saveType == 1)
        {
          // Only use the lower byte
          if (segaSram16bit > 0)
          {
            OSCR::Storage::Shared::buffer[(currWord * 2) + 0] = (myWord & 0xFF);
            OSCR::Storage::Shared::buffer[(currWord * 2) + 1] = (myWord & 0xFF);
          }
          else
          {
            OSCR::Storage::Shared::buffer[currWord] = (myWord & 0xFF);
          }
        }
        else if (saveType == 3) // BOTH
        {
          OSCR::Storage::Shared::putWord(currWord * 2, myWord, Endian::MSBFirst);
        }
      }

      OSCR::Storage::Shared::writeBuffer((saveType == 3 || segaSram16bit > 0) ? 512 : 256);
    }
"""


def canonical(text):
    text = re.sub(r"//[^\n]*", "", text)
    return re.sub(r"\s+", "", text)


def extract_sram(source):
    start = "  void readSram()\n"
    end = "\n    if (segaSram16bit == 2)"
    if source.count(start) != 1:
        raise ValueError("Pinned MegaDrive readSram marker changed")
    body = source[source.index(start):]
    first = body.index("    for (uint32_t currBuffer = sramBase;")
    last = body.index(end, first)
    loop = body[first:last]
    if canonical(loop) != canonical(EXPECTED_SRAM_LOOP):
        raise ValueError("Pinned MegaDrive SRAM read loop changed; review required")

    def replace_one(before, after):
        # This is a deterministic host/storage adaptation, not another reader.
        nonlocal loop
        if loop.count(before) != 1:
            raise ValueError("MegaDrive SRAM patch anchor changed: " + before)
        loop = loop.replace(before, after)

    # Original sramSize is a byte count for 16-bit SRAM and a word count for
    # 8-bit SRAM. Linux supplies an explicit word count for all layouts.
    # Limit the last block as well, never touch bytes beyond the save geometry.
    replace_one("      for (uint16_t currWord = 0; currWord < 256; currWord++)",
                "      if (io->cancelled(io->context)) throw std::runtime_error(\"cancelled\");\n"
                "      const uint16_t remaining = static_cast<uint16_t>(sramBase + sramSize - currBuffer);\n"
                "      const uint16_t limit = remaining < 256u ? remaining : 256u;\n"
                "      for (uint16_t currWord = 0; currWord < limit; currWord++)")
    loop = loop.replace("OSCR::Storage::Shared::buffer", "buffer")
    replace_one("OSCR::Storage::Shared::putWord(currWord * 2, myWord, Endian::MSBFirst);",
                "buffer[currWord * 2] = static_cast<uint8_t>(myWord >> 8);\n"
                "          buffer[currWord * 2 + 1] = static_cast<uint8_t>(myWord);")
    replace_one("OSCR::Storage::Shared::writeBuffer((saveType == 3 || segaSram16bit > 0) ? 512 : 256);",
                "if (io->write(io->context, buffer, saveType == 3 ? limit * 2u : limit))\n"
                "        throw std::runtime_error(\"save output rejected\");")
    return ('  void readPackedSram(uint32_t sramBase, uint32_t sramSize, uint8_t saveType,\n'
            '                      const retrode3_host_io_v1 *io)\n'
            '  {\n'
            '    if (sramBase != 0x100000u || !sramSize || sramSize > 32768u ||\n'
            '        saveType < 1u || saveType > 3u || !io ||\n'
            '        io->abi_version != RETRODE3_CORE_OPERATION_ABI_V1 ||\n'
            '        io->struct_size < sizeof(*io) || !io->write || !io->cancelled)\n'
            '      throw std::runtime_error("invalid packed MegaDrive SRAM read");\n'
            '    // The host publishes raw packed saves, not emulator-specific padding.\n'
            '    const unsigned segaSram16bit = 0;\n'
            '    uint8_t buffer[512];\n'
            + loop + '  }\n')


# Exact pinned upstream SRAM write loop. The Linux transport deliberately
# receives the selected lane, so an 8-bit save never writes the unused lane.
EXPECTED_SRAM_WRITE_LOOP = """    // Write to the lower byte
    if (saveType == 1)
    {
      for (uint32_t currByte = sramBase; currByte < sramBase + sramSize; currByte++)
      {
        if (segaSram16bit > 0)
        {
          // skip high byte
          OSCR::Storage::Shared::sharedFile.read();
        }

        uint16_t data = OSCR::Storage::Shared::sharedFile.read() & 0xFF;
        writeWord(currByte, data);
      }
    }
    else if (saveType == 2) // Write to the upper byte
    {
      for (uint32_t currByte = sramBase; currByte < sramBase + sramSize; currByte++)
      {
        uint16_t data = (OSCR::Storage::Shared::sharedFile.read() << 8) & 0xFF00;

        writeWord(currByte, data);

        if (segaSram16bit > 0)
        {
          // skip low byte
          OSCR::Storage::Shared::sharedFile.read();
        }
      }
    }
    else if (saveType == 3) // Write to both bytes
    {
      for (uint32_t currByte = sramBase; currByte < sramBase + sramSize; currByte++)
      {
        uint16_t data = (OSCR::Storage::Shared::sharedFile.read() << 8) & 0xFF00;

        data |= (OSCR::Storage::Shared::sharedFile.read() & 0xFF);

        writeWord(currByte, data);
      }
    }
    else
      OSCR::UI::error(FS(OSCR::Strings::Errors::UnknownType));

"""


def extract_sram_write(source):
    start = "  void writeSram()\n"
    if source.count(start) != 1:
        raise ValueError("Pinned MegaDrive writeSram marker changed")
    body = source[source.index(start):]
    first = body.index("    // Write to the lower byte")
    last = body.index("    OSCR::Storage::Shared::close();", first)
    loop = body[first:last]
    if canonical(loop) != canonical(EXPECTED_SRAM_WRITE_LOOP):
        raise ValueError("Pinned MegaDrive SRAM write loop changed; review required")
    read = "OSCR::Storage::Shared::sharedFile.read()"
    write = "writeWord(currByte, data);"
    error = "OSCR::UI::error(FS(OSCR::Strings::Errors::UnknownType));"
    if loop.count(read) != 6 or loop.count(write) != 3 or loop.count(error) != 1:
        raise ValueError("MegaDrive SRAM write patch anchors changed")
    loop = loop.replace(read, "nextByte()")
    loop = loop.replace(write, "if (cancelled(context)) throw std::runtime_error(\"cancelled\");\n"
                              "        if (writeWord(context, currByte, data, saveType))\n"
                              "          throw std::runtime_error(\"SRAM word write rejected\");")
    loop = loop.replace(error, 'throw std::runtime_error("unknown save type");')
    return ('  void writePackedSram(uint32_t sramBase, uint32_t sramSize, uint8_t saveType,\n'
            '                       const uint8_t *input, size_t size, void *context,\n'
            '                       SaveWordWriteFn writeWord, retrode3_core_cancel_v1_fn cancelled)\n'
            '  {\n'
            '    if (sramBase != 0x100000u || !sramSize || sramSize > 32768u ||\n'
            '        saveType < 1u || saveType > 3u || !input || !writeWord || !cancelled ||\n'
            '        size != sramSize * (saveType == 3u ? 2u : 1u))\n'
            '      throw std::runtime_error("invalid packed MegaDrive SRAM write");\n'
            '    const unsigned segaSram16bit = 0;\n'
            '    size_t pos = 0;\n'
            '    const auto nextByte = [&]() -> uint8_t {\n'
            '      if (pos >= size) throw std::runtime_error("truncated save input");\n'
            '      return input[pos++];\n'
            '    };\n'
            + loop + '    if (pos != size) throw std::runtime_error("incomplete save consumption");\n'
            '  }\n')


def extract(source):
    for marker in (WORD_START, WORD_END, COPY_START, COPY_END):
        if source.count(marker) != 1:
            raise ValueError("Pinned upstream MegaDrive.cpp marker changed: " + marker.strip())
    word = source[source.index(WORD_START):source.index(WORD_END)]
    if canonical(word) != canonical(EXPECTED_WORD):
        raise ValueError("Original MegaDrive readWord GPIO/timing code changed; review required")
    helper = source[source.index(COPY_START):source.index(COPY_END)]
    if canonical(helper) != canonical(EXPECTED_HELPER) or re.search(
            r"\b(?:PORT[A-L]|PIN[A-L]|DDR[A-L]|NOP)\b", helper):
        raise ValueError("Original MegaDrive ROM-name helper changed")
    return ('// GENERATED FROM PINNED OSCR C++ MegaDrive.cpp. Do not edit.\n'
            '// Original method and naming helper retained; AVR bus replaced by Linux HAL.\n'
            '#include "retrode3/oscr_md_compat.h"\n'
            '#include <stdexcept>\n'
            'namespace OSCR { namespace Cores { namespace MegaDrive {\n'
            '  uint16_t readWord(uint32_t myAddress)\n'
            '  {\n'
            '    return OSCR::RetroDe3::readWord(myAddress);\n'
            '  }\n\n'
            + helper + '\n' + extract_sram(source) + '\n' + extract_sram_write(source) + '\n}}}\n')


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--upstream", default="third_party/oscr-firmware/src/cores/MegaDrive.cpp")
    parser.add_argument("--output", default="build/migration/oscr_md_core.cpp")
    args = parser.parse_args(argv)
    with io.open(args.upstream, "r", encoding="utf-8") as handle:
        generated = extract(handle.read())
    parent = os.path.dirname(os.path.abspath(args.output))
    if not os.path.isdir(parent):
        try:
            os.makedirs(parent)
        except OSError:
            if not os.path.isdir(parent):
                raise
    with io.open(args.output, "w", encoding="utf-8") as handle:
        handle.write(generated)
    print("Generated original OSCR MegaDrive readWord:", args.output)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError) as exc:
        print("OSCR migration aborted: " + str(exc), file=sys.stderr)
        sys.exit(2)
