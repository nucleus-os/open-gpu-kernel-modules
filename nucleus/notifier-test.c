/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../kernel-open/common/inc/nucleus-display.h"

int main(void)
{
    struct nucleus_slot slots[2] = {0};
    struct nucleus_watch a = {0}, b = {0};
    unsigned int old[] = {2u<<30, ~0u, 7, 2u<<30, ~0u, 7};
    unsigned int start[] = {1u<<30, 32, 8, 1u<<30, 32, 8};
    unsigned int done[] = {2u<<30, 32, 8, 2u<<30, 32, 8};
    unsigned int i;

    assert(nucleusInBlank(978624, 1000000, 299943, 333333));
    assert(!nucleusInBlank(966610, 1000000, 299943, 333333));
    assert(!nucleusInBlank(1299944, 1000000, 299943, 333333));
    assert(!nucleusInBlank(978624, 9333333, 299943, 333333));
    assert(!nucleusInBlank(1, ~0ULL, 1, 2));
    assert(!nucleusInBlank(0, 1, 1, 3));

    /* Neither a provisional nor a rejected flip can report a start. */
    nucleusBind(slots, &a, old);
    assert(!nucleusObserve(slots, start));
    nucleusResolve(slots, &a, 0);
    nucleusResolve(slots, &a, 1);
    assert(!nucleusObserve(slots, start));
    nucleusBind(slots, &a, old);
    nucleusResolve(slots, &a, 1);
    nucleusBind(slots+1, &b, old);
    nucleusResolve(slots+1, &b, 1);
    assert(!nucleusObserve(slots, old));
    for (i = 0; i < 6; i++) {
        start[i] ^= 1;
        assert(!nucleusObserve(slots, start));
        start[i] ^= 1;
    }
    assert(nucleusObserve(slots, start) == (8ULL<<32)+32);
    assert(!slots->watch && !nucleusObserve(slots, start));
    assert(slots[1].watch == &b && !nucleusObserve(slots+1, done));
    assert(!slots[1].watch && !nucleusObserve(slots+1, start));

    /* A late resolve or cancellation cannot affect a reused slot. */
    nucleusBind(slots, &a, old);
    nucleusBind(slots, &b, done);
    nucleusResolve(slots, &a, 1);
    assert(!slots->accepted);
    nucleusResolve(slots, &b, 1);
    nucleusResolve(slots, &a, 0);
    assert(slots->accepted && slots->watch == &b);
    assert(!nucleusObserve(slots, start));
    start[1] = start[4] = 1;
    start[2] = start[5] = 9;
    assert(!nucleusObserve(slots, start));
    start[1] = start[4] = 64;
    assert(nucleusObserve(slots, start) == (9ULL<<32)+64);
    assert(!slots->watch && !slots->accepted);

    nucleusBind(slots, &a, start);
    nucleusResolve(slots, &a, 1);
    assert(!slots->watch && !slots->accepted);
    nucleusBind(slots, &a, old);
    nucleusResolve(slots, &a, 1);
    nucleusResolve(slots, &a, 0);
    assert(!slots->watch && !nucleusObserve(slots, start));
    return 0;
}
