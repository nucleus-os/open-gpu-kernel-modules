/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../kernel-open/common/inc/nucleus-notifier.h"

static void sweep(void)
{
    struct nucleus_sweep s = {0};
    unsigned long long target, first = 1ULL << 40;
    const int offsets[] = {-500000, 500000, -100000, 100000,
                           -20000, 20000, -2000, 2000};
    unsigned int i;

    for (i = 0; i < 18; ++i) {
        unsigned long long r = first + i * 50000000ULL;
        unsigned long long expected = r + 8311973 + offsets[i % 8];
        assert(nucleusSweepStep(&s, r - 7000000, &target) == 0 && !target);
        nucleusSweepRaster(&s, r - 8333333);
        assert(!s.raster);
        nucleusSweepRaster(&s, r);
        nucleusSweepRaster(&s, r + 8333333);
        assert(s.raster == r);
        assert(nucleusSweepStep(&s, expected - 1, &target) == 1);
        assert(target == expected);
    }
    assert(nucleusSweepStep(&s, first + 900000000, &target) == 0 && !target);
    assert(nucleusSweepStep(&s, first + 910000000, &target) == -1 && !target);

    s = (struct nucleus_sweep){0};
    assert(nucleusSweepStep(&s, 1, &target) == 0);
    assert(nucleusSweepStep(&s, 2, &target) == -1 && !target);
    assert(nucleusSweepStep(&s, 0, &target) == -1);
    nucleusSweepRaster(&s, 100);
    assert(nucleusSweepStep(&s, 101, &target) == -1 && !target);
    assert(nucleusSweepStep(&s, 1, &target) == 0);
    nucleusSweepRaster(&s, 9000000);
    assert(nucleusSweepStep(&s, 9000001, &target) == -1 && !target);
    assert(nucleusSweepStep(&s, 1, &target) == 0);
    nucleusSweepRaster(&s, 1000);
    assert(nucleusSweepStep(&s, 999, &target) == -1 && !target);
    assert(nucleusSweepStep(&s, ~0ULL - 10, &target) == 0);
    nucleusSweepRaster(&s, ~0ULL - 1);
    assert(nucleusSweepStep(&s, ~0ULL, &target) == -1 && !target);
    for (i = 0; i < 2; ++i) {
        s = (struct nucleus_sweep){0};
        assert(nucleusSweepStep(&s, 1, &target) == 0);
        nucleusSweepRaster(&s, 100);
        assert(nucleusSweepStep(&s, 7812073 + i, &target) == 2);
        assert(target == 7812073);
    }
}

int main(void)
{
    struct nucleus_slot slots[2] = {0};
    unsigned int old[] = {2u<<30, ~0u, 7, 2u<<30, ~0u, 7};
    unsigned int start[] = {1u<<30, 32, 8, 1u<<30, 32, 8};
    unsigned int done[] = {2u<<30, 32, 8, 2u<<30, 32, 8};
    unsigned int i;

    sweep();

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
