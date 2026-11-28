#include "retrode3/json_v3.h"
#include <cassert>
#include <stdexcept>
#include <string>

static std::string array_with_nodes(unsigned nodes)
{
    std::string s = "[";
    for (unsigned i = 1; i < nodes; ++i) {
        if (i != 1) s += ",";
        s += "0";
    }
    return s + "]";
}

template <typename Parser>
static void rejects(Parser parse, const std::string &s)
{
    bool rejected = false;
    try { parse(s); }
    catch (const std::runtime_error &) { rejected = true; }
    assert(rejected);
}

int main()
{
    using namespace retrode3;
    assert(parse_json_v3(array_with_nodes(2048)).array.size() == 2047);
    rejects(parse_json_v3, array_with_nodes(2049));
    assert(parse_capability_json_v3(array_with_nodes(2049)).array.size() == 2048);
    assert(parse_capability_json_v3(array_with_nodes(8192)).array.size() == 8191);
    rejects(parse_capability_json_v3, array_with_nodes(8193));
    std::string deep = std::string(21, '[') + "0" + std::string(21, ']');
    rejects(parse_json_v3, deep);
    rejects(parse_capability_json_v3, deep);
    rejects(parse_capability_json_v3, "{\"x\":0,\"x\":1}");
    rejects(parse_capability_json_v3, std::string(65537, ' '));
}
