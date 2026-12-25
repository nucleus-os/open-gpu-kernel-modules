/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../src/nvidia-modeset/include/nucleus-raster.h"

int main(void)
{
    struct NucleusRasterPoint last = {0};
    struct NucleusRasterPoint p = {1798239584468711264ULL, 1186810000, 4400, 2250, 3, 1};
    assert(!nucleusRasterPeriods(&last, p));
    assert(!nucleusRasterPeriods(&last, p));
    p.timer += 8341664;
    assert(nucleusRasterPeriods(&last, p) == 1);
    p.timer += 11678362912ULL;
    assert(nucleusRasterPeriods(&last, p) == 1400);
    p.timer += 11761779808ULL;
    assert(nucleusRasterPeriods(&last, p) == 1410);
    p.timer += 4170844;
    assert(!nucleusRasterPeriods(&last, p));
    p.timer += 25025064000ULL;
    assert(!nucleusRasterPeriods(&last, p));
    p.head++;
    p.timer += 8341696;
    assert(!nucleusRasterPeriods(&last, p));
    p.line++;
    p.timer += 8341696;
    assert(!nucleusRasterPeriods(&last, p));
    p.hz = 1188000000;
    p.timer += 8333333;
    assert(!nucleusRasterPeriods(&last, p));
    p.timer += 20000000000ULL;
    assert(nucleusRasterPeriods(&last, p) == 2400);
    p.timer = 1;
    assert(!nucleusRasterPeriods(&last, p) && !last.timer);
    p.timer += 8333333;
    assert(!nucleusRasterPeriods(&last, p));
    assert(!nucleusRasterPeriods(&last, (struct NucleusRasterPoint){0}));
    assert(!last.timer);
    assert(!nucleusRasterPeriods(&last, (struct NucleusRasterPoint){~0ULL, 1, 65535, 65535, 0, 0}));
    assert(!nucleusRasterPeriods(&last, (struct NucleusRasterPoint){1, 0, 0, 0, 0, 0}));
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
