#include "retrode3/core_save_v1.h"
#include <assert.h>

int main(void)
{
    retrode3_save_plan_v1 p = { sizeof(p), RETRODE3_SAVE_SRAM_V1, 1024u };
    assert(retrode3_save_plan_valid_v1(&p));
    p.size_bytes = 32768u;
    assert(retrode3_save_plan_valid_v1(&p));
    p.size_bytes = RETRODE3_SAVE_MAX_BYTES_V1;
    assert(retrode3_save_plan_valid_v1(&p));
    p.size_bytes++;
    assert(!retrode3_save_plan_valid_v1(&p));
    p.size_bytes = 0;
    assert(!retrode3_save_plan_valid_v1(&p));
    p.size_bytes = 1024u;
    p.kind = RETRODE3_SAVE_FRAM_V1;
    assert(retrode3_save_plan_valid_v1(&p));
    p.kind = RETRODE3_SAVE_NONE_V1;
    assert(!retrode3_save_plan_valid_v1(&p));
    p.kind = 99u;
    assert(!retrode3_save_plan_valid_v1(&p));
    p.kind = RETRODE3_SAVE_SRAM_V1;
    p.struct_size--;
    assert(!retrode3_save_plan_valid_v1(&p));
    assert(!retrode3_save_plan_valid_v1(0));
    return 0;
}
