/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../kernel-open/common/inc/nucleus-notifier.h"

int main(void)
{
    struct nucleus_slot slots[2] = {0};
    unsigned int old[] = {2u<<30, ~0u, 7, 2u<<30, ~0u, 7};
    unsigned int start[] = {1u<<30, 32, 8, 1u<<30, 32, 8};
    unsigned int done[] = {2u<<30, 32, 8, 2u<<30, 32, 8};
    unsigned int i;

    assert(!nucleusProbeThreshold(0));
    assert(nucleusProbeThreshold(1ULL << 32) == (1ULL << 32) + 12000000);
    assert(nucleusProbeThreshold(~0ULL - 12000000) == ~0ULL);
    assert(!nucleusProbeThreshold(~0ULL - 11999999));

    assert(nucleusInBlank(978624, 1000000, 299943, 333333));
    assert(!nucleusInBlank(966610, 1000000, 299943, 333333));
    assert(!nucleusInBlank(1299944, 1000000, 299943, 333333));
    assert(!nucleusInBlank(978624, 9333333, 299943, 333333));
    assert(!nucleusInBlank(1, ~0ULL, 1, 2));
    assert(!nucleusInBlank(0, 1, 1, 3));

    nucleusBind(slots, 1, 300, old);
    assert(!nucleusObserve(slots, start));
    nucleusResolve(slots, 1, 0);
    nucleusResolve(slots, 1, 1);
    assert(!nucleusObserve(slots, start));
    nucleusBind(slots, 2, 300, old);
    nucleusResolve(slots, 2, 1);
    nucleusBind(slots+1, 3, 301, old);
    nucleusResolve(slots+1, 3, 1);
    assert(!nucleusObserve(slots, old));
    for (i = 0; i < 6; i++) {
        start[i] ^= 1;
        assert(!nucleusObserve(slots, start));
        start[i] ^= 1;
    }
    assert(nucleusObserve(slots, start) == NUCLEUS_BEGUN);
    assert(slots->begun == (8ULL<<32)+32 && slots->fb == 300);
    assert(!nucleusObserve(slots, start));
    assert(nucleusObserve(slots+1, done) == NUCLEUS_UNRESOLVED);
    assert(nucleusObserve(slots, done) == NUCLEUS_CONFIRMED);
    assert(!nucleusObserve(slots, done));

    nucleusBind(slots, 4, 302, done);
    nucleusResolve(slots, 2, 1);
    assert(!slots->accepted);
    nucleusResolve(slots, 4, 1);
    assert(!nucleusObserve(slots, start));
    start[1] = start[4] = 1;
    start[2] = start[5] = 9;
    assert(!nucleusObserve(slots, start));
    start[1] = start[4] = 64;
    assert(nucleusObserve(slots, start) == NUCLEUS_BEGUN);
    done[1] = done[4] = 96;
    assert(nucleusObserve(slots, done) == NUCLEUS_CONFLICT);
    assert(!slots->accepted);
    nucleusBind(slots, 5, 303, start);
    nucleusResolve(slots, 5, 1);
    assert(!slots->accepted);
    nucleusBind(slots, 6, 0, old);
    nucleusResolve(slots, 6, 1);
    assert(!slots->accepted);
    return 0;
}
