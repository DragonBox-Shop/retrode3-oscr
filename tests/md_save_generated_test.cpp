#include "retrode3/oscr_md_compat.h"
#include <cassert>
#include <stdexcept>
#include <vector>

namespace {
std::vector<uint32_t> addresses;
struct Sink {
    std::vector<uint8_t> bytes;
    bool cancel;
    bool reject;
};
int write(void *opaque, const void *p, size_t n) {
    Sink &s = *static_cast<Sink *>(opaque);
    if (s.reject) return -1;
    const uint8_t *b = static_cast<const uint8_t *>(p);
    s.bytes.insert(s.bytes.end(), b, b + n);
    return 0;
}
int cancelled(void *opaque) { return static_cast<Sink *>(opaque)->cancel; }
struct WriteSink {
    std::vector<uint32_t> addresses;
    std::vector<uint16_t> words;
    uint8_t kind;
    size_t cancel_after;
    size_t reject_after;
};
int save_word(void *opaque, uint32_t addr, uint16_t word, uint8_t kind) {
    WriteSink &s = *static_cast<WriteSink *>(opaque);
    assert(kind == s.kind);
    if (s.addresses.size() >= s.reject_after) return -1;
    s.addresses.push_back(addr);
    s.words.push_back(word);
    return 0;
}
int write_cancelled(void *opaque) {
    WriteSink &s = *static_cast<WriteSink *>(opaque);
    return s.addresses.size() >= s.cancel_after;
}
uint16_t sample(uint32_t addr) {
    return static_cast<uint16_t>((addr * 37u) ^ 0x7be1u);
}
}
namespace OSCR { namespace RetroDe3 {
uint16_t readWord(uint32_t addr) {
    addresses.push_back(addr);
    return sample(addr);
}
}}
int main() {
    using OSCR::Cores::MegaDrive::readPackedSram;
    for (uint8_t kind = 1; kind <= 3; ++kind) {
        for (uint32_t words : {1u, 255u, 256u, 257u, 32768u}) {
            addresses.clear();
            Sink sink = {{}, false, false};
            retrode3_host_io_v1 io = {RETRODE3_CORE_OPERATION_ABI_V1, sizeof(io), &sink, write, cancelled};
            readPackedSram(0x100000u, words, kind, &io);
            assert(addresses.size() == words);
            assert(sink.bytes.size() == words * (kind == 3 ? 2u : 1u));
            size_t pos = 0;
            for (uint32_t i = 0; i < words; ++i) {
                assert(addresses[i] == 0x100000u + i);
                uint16_t word = sample(addresses[i]);
                if (kind & 2u) assert(sink.bytes[pos++] == static_cast<uint8_t>(word >> 8));
                if (kind & 1u) assert(sink.bytes[pos++] == static_cast<uint8_t>(word));
            }
        }
    }
    Sink sink = {{}, true, false};
    retrode3_host_io_v1 io = {RETRODE3_CORE_OPERATION_ABI_V1, sizeof(io), &sink, write, cancelled};
    addresses.clear();
    try { readPackedSram(0x100000u, 257u, 1u, &io); assert(false); }
    catch (const std::runtime_error &) {}
    assert(addresses.empty() && sink.bytes.empty());
    sink.cancel = false;
    sink.reject = true;
    try { readPackedSram(0x100000u, 257u, 1u, &io); assert(false); }
    catch (const std::runtime_error &) {}
    assert(addresses.size() == 256u && sink.bytes.empty());
    addresses.clear();
    for (uint32_t words : {0u, 32769u}) {
        try { readPackedSram(0x100000u, words, 1u, &io); assert(false); }
        catch (const std::runtime_error &) {}
    }
    assert(addresses.empty());

    using OSCR::Cores::MegaDrive::writePackedSram;
    for (uint8_t kind = 1; kind <= 3; ++kind) {
        for (uint32_t words : {1u, 255u, 256u, 257u, 32768u}) {
            std::vector<uint8_t> input;
            for (uint32_t i = 0; i < words; ++i) {
                const uint16_t word = sample(0x100000u + i);
                if (kind & 2u) input.push_back(static_cast<uint8_t>(word >> 8));
                if (kind & 1u) input.push_back(static_cast<uint8_t>(word));
            }
            WriteSink w = {{}, {}, kind, words + 1u, words + 1u};
            writePackedSram(0x100000u, words, kind, input.data(), input.size(),
                            &w, save_word, write_cancelled);
            assert(w.addresses.size() == words);
            for (uint32_t i = 0; i < words; ++i) {
                assert(w.addresses[i] == 0x100000u + i);
                const uint16_t mask = kind == 1u ? 0x00ffu :
                    kind == 2u ? 0xff00u : 0xffffu;
                assert(w.words[i] == (sample(w.addresses[i]) & mask));
            }
        }
    }
    const uint8_t input[] = {0x12, 0x34, 0x56};
    WriteSink w = {{}, {}, 1u, 1u, 4u};
    try {
        writePackedSram(0x100000u, 3u, 1u, input, sizeof(input),
                        &w, save_word, write_cancelled);
        assert(false);
    } catch (const std::runtime_error &) {}
    assert(w.addresses.size() == 1u);
    w.addresses.clear(); w.words.clear(); w.cancel_after = 4u; w.reject_after = 1u;
    try {
        writePackedSram(0x100000u, 3u, 1u, input, sizeof(input),
                        &w, save_word, write_cancelled);
        assert(false);
    } catch (const std::runtime_error &) {}
    assert(w.addresses.size() == 1u);
    w.addresses.clear(); w.words.clear();
    for (size_t size : {0u, 2u, 4u}) {
        try {
            writePackedSram(0x100000u, 3u, 1u, input, size,
                            &w, save_word, write_cancelled);
            assert(false);
        } catch (const std::runtime_error &) {}
        assert(w.addresses.empty());
    }
}
