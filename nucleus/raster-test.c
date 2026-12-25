/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../src/nvidia-modeset/include/nucleus-raster.h"

int main(void)
{
    for (unsigned end = 0; end < 65535; ++end) {
        unsigned trigger = nvNucleusTriggerLine(end);
        assert(trigger <= end);
        assert(trigger == (end != 0));
        assert(nvNucleusActiveOffset(end, trigger, 65535, 1000000000ULL) ==
               (end + 1ULL - trigger) * 65535);
    }
    assert(nvNucleusActiveOffset(0, 0, 2200, 148500000) == 14814);
    assert(nvNucleusActiveOffset(81, 1, 4400, 1188000000) == 299943);
    assert(nvNucleusActiveOffset(40, 1, 2200, 148500000) == 592560);
    return 0;
}
