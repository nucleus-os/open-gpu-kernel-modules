/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../kernel-open/common/inc/bitmeadow-display.h"

int main(void)
{
    struct bitmeadow_slot slots[2] = {0};
    struct bitmeadow_watch a = {0}, b = {0};
    unsigned int old[] = {2u<<30, ~0u, 7, 2u<<30, ~0u, 7};
    unsigned int start[] = {1u<<30, 32, 8, 1u<<30, 32, 8};
    unsigned int done[] = {2u<<30, 32, 8, 2u<<30, 32, 8};
    unsigned int i;

    assert(bitmeadowInBlank(978624, 1000000, 299943, 333333));
    assert(!bitmeadowInBlank(966610, 1000000, 299943, 333333));
    assert(!bitmeadowInBlank(1299944, 1000000, 299943, 333333));
    assert(!bitmeadowInBlank(978624, 9333333, 299943, 333333));
    assert(!bitmeadowInBlank(1, ~0ULL, 1, 2));
    assert(!bitmeadowInBlank(0, 1, 1, 3));

    /* Neither a provisional nor a rejected flip can report a start. */
    bitmeadowBind(slots, &a, old);
    assert(!bitmeadowObserve(slots, start));
    bitmeadowResolve(slots, &a, 0);
    bitmeadowResolve(slots, &a, 1);
    assert(!bitmeadowObserve(slots, start));
    bitmeadowBind(slots, &a, old);
    bitmeadowResolve(slots, &a, 1);
    bitmeadowBind(slots+1, &b, old);
    bitmeadowResolve(slots+1, &b, 1);
    assert(!bitmeadowObserve(slots, old));
    for (i = 0; i < 6; i++) {
        start[i] ^= 1;
        assert(!bitmeadowObserve(slots, start));
        start[i] ^= 1;
    }
    assert(bitmeadowObserve(slots, start) == (8ULL<<32)+32);
    assert(!slots->watch && !bitmeadowObserve(slots, start));
    assert(slots[1].watch == &b && !bitmeadowObserve(slots+1, done));
    assert(!slots[1].watch && !bitmeadowObserve(slots+1, start));

    /* A late resolve or cancellation cannot affect a reused slot. */
    bitmeadowBind(slots, &a, old);
    bitmeadowBind(slots, &b, done);
    bitmeadowResolve(slots, &a, 1);
    assert(!slots->accepted);
    bitmeadowResolve(slots, &b, 1);
    bitmeadowResolve(slots, &a, 0);
    assert(slots->accepted && slots->watch == &b);
    assert(!bitmeadowObserve(slots, start));
    start[1] = start[4] = 1;
    start[2] = start[5] = 9;
    assert(!bitmeadowObserve(slots, start));
    start[1] = start[4] = 64;
    assert(bitmeadowObserve(slots, start) == (9ULL<<32)+64);
    assert(!slots->watch && !slots->accepted);

    bitmeadowBind(slots, &a, start);
    bitmeadowResolve(slots, &a, 1);
    assert(!slots->watch && !slots->accepted);
    bitmeadowBind(slots, &a, old);
    bitmeadowResolve(slots, &a, 1);
    bitmeadowResolve(slots, &a, 0);
    assert(!slots->watch && !bitmeadowObserve(slots, start));
    return 0;
}
