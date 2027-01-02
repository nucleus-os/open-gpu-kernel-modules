/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include "../src/nvidia-modeset/include/bitmeadow-clock.h"

static struct BitmeadowSample sample(BitmeadowNs cpu, BitmeadowNs gpu)
{
    /* Symmetric outer window with a 10 us radius bound. */
    return (struct BitmeadowSample){cpu - 30000, cpu, cpu + 30000, gpu};
}

static void exercise(int ppm)
{
    const BitmeadowNs cpu = 70000000000ULL, gpu = 1798227612075894304ULL;
    const BitmeadowNs second = 1000000000, tick = 1000000000 + ppm * 1000;
    struct BitmeadowClock c = {0};
    struct BitmeadowProjection p;

    assert(bitmeadowProject(&c, gpu, cpu).state == BITMEADOW_CLOCK_INVALID);
    assert(bitmeadowCalibrate(&c, sample(cpu, gpu)) == BITMEADOW_CAL_FIRST);
    assert(bitmeadowProject(&c, gpu, cpu+30000).state == BITMEADOW_CLOCK_WARMING);
    assert(bitmeadowCalibrate(&c, sample(cpu+second, gpu+tick)) == BITMEADOW_CAL_REANCHOR);
    assert(c.gpuSpan == 0);
    assert(bitmeadowCalibrate(&c, sample(cpu+2*second, gpu+2*tick)) == BITMEADOW_CAL_FIT);
    assert(c.gpuSpan == 2*tick);
    p = bitmeadowProject(&c, gpu+12*tick, cpu+12*second+20000);
    assert(p.state == BITMEADOW_CLOCK_TRACKING && p.raw == cpu+12*second);
    assert(p.error == 10000+100000+10*tick/200000+3);
    assert(bitmeadowProject(&c, gpu+3*tick, cpu+3*second-1).state == BITMEADOW_CLOCK_FUTURE);
    assert(bitmeadowProject(&c, gpu+15*tick, cpu+15*second).state == BITMEADOW_CLOCK_EXPIRED);
    assert(bitmeadowProject(&c, 1, cpu+3*second).state == BITMEADOW_CLOCK_DISCONTINUITY);
    assert(bitmeadowProject(&c, ~0ULL, cpu+3*second).state == BITMEADOW_CLOCK_DISCONTINUITY);
    /* A queued interrupt slightly before the latest observation. */
    p = bitmeadowProject(&c, gpu+2*tick-tick/100, cpu+2*second+30000);
    assert(p.state == BITMEADOW_CLOCK_TRACKING && p.raw == cpu+2*second-second/100);
    bitmeadowCalibrate(&c, sample(cpu+3*second, gpu+3*tick));
    assert(c.gpuSpan == 2*tick && c.anchor.cpu == cpu+3*second);
    bitmeadowCalibrate(&c, sample(cpu+32*second, gpu+32*tick));
    assert(c.gpuSpan == 30*tick);
    assert(bitmeadowCalibrate(&c, sample(cpu+63*second, gpu+63*tick)) == BITMEADOW_CAL_HISTORY);
    assert(!c.gpuSpan && c.anchor.cpu == cpu+63*second);
}

static void reject(void)
{
    struct BitmeadowClock c = {0};
    struct BitmeadowSample a = sample(10000000000, 10000000000);
    struct BitmeadowSample b = sample(12000000000, 12000000000);
    bitmeadowCalibrate(&c, a);
    bitmeadowCalibrate(&c, b);
    assert(bitmeadowCalibrate(&c, sample(14000000000, 14000200000)) == BITMEADOW_CAL_DRIFT);
    assert(!c.gpuSpan); /* implausible change from a stable rate */
    assert(bitmeadowCalibrate(&c, sample(16000000000, 100)) == BITMEADOW_CAL_NONMONOTONIC);
    assert(!c.gpuSpan && c.anchor.gpu == 100);
    assert(bitmeadowCalibrate(&c, sample(18000000000, 2010000100)) == BITMEADOW_CAL_STEP);
    assert(!c.gpuSpan);
    bitmeadowCalibrate(&c, a);
    assert(!c.gpuSpan && c.anchor.cpu == a.cpu);
    b.before = b.cpu-150002;
    b.after = b.cpu+150002;
    assert(bitmeadowCalibrate(&c, b) == BITMEADOW_CAL_APERTURE);
    assert(!c.anchor.gpu);
    b.after = b.cpu-1;
    assert(bitmeadowCalibrate(&c, b) == BITMEADOW_CAL_BRACKET);
    assert(!c.anchor.gpu);
    a.before = a.cpu-150000;
    a.after = a.cpu+150000;
    b.after = b.cpu+149998;
    bitmeadowCalibrate(&c, a);
    bitmeadowCalibrate(&c, b);
    assert(bitmeadowProject(&c, 22000000000, 22000020000).state == BITMEADOW_CLOCK_UNCERTAIN);
    assert(bitmeadowCalibrate(&c, (struct BitmeadowSample){0}) == BITMEADOW_CAL_MISSING);
    assert(!c.anchor.gpu && !c.gpuSpan);
    assert(bitmeadowCalibrate(&c, a) == BITMEADOW_CAL_FIRST);
    assert(bitmeadowCalibrate(&c, b) == BITMEADOW_CAL_FIT);

    /* Both adjacent steps fit within their aperture allowances, but
     * accumulated skew exceeds the full baseline's uncertainty. */
    c = (struct BitmeadowClock){0};
    bitmeadowCalibrate(&c, sample(10000000000, 10000000000));
    assert(bitmeadowCalibrate(&c, sample(11000000000, 11000515000)) == BITMEADOW_CAL_REANCHOR);
    assert(bitmeadowCalibrate(&c, sample(12000000000, 12001030000)) == BITMEADOW_CAL_RATE);
    assert(!c.gpuSpan && c.anchor.cpu == 12000000000);
}

/* Enumerate all three winner positions, integer rounding, preemption
 * before and after the reads and ties (RM keeps the first minimum). */
static void aperture(void)
{
    unsigned int x, y, z, before, after;
    for (x = 0; x <= 12; x++)
    for (y = 0; y <= 12; y++)
    for (z = 0; z <= 12; z++)
    for (before = 0; before <= 6; before++)
    for (after = 0; after <= 6; after++) {
        unsigned int w = x, start = 100;
        if (y < w) { w = y; start = 100 + x; }
        if (z < w) { w = z; start = 100 + x + y; }
        struct BitmeadowSample s = {
            100 - before, start + w / 2, 100 + x + y + z + after, 1
        };
        assert(bitmeadowAperture(s) >= w);
        assert(bitmeadowRadius(s) >= s.cpu - start);
        assert(bitmeadowRadius(s) >= start + w - s.cpu);
    }
    struct BitmeadowClock c = {0};
    struct BitmeadowSample s = {1, 150001, 300001, 100};
    assert(bitmeadowAperture(s) == 100000);
    assert(bitmeadowCalibrate(&c, s) == BITMEADOW_CAL_FIRST);
    s.after += 3;
    assert(bitmeadowCalibrate(&c, s) == BITMEADOW_CAL_APERTURE);
    assert(!c.anchor.gpu);
    s.cpu = s.before + 10;
    s.after = s.before + 100000000;
    assert(bitmeadowCalibrate(&c, s) == BITMEADOW_CAL_APERTURE);
}

/* Actual RM samples and trigger reads from the two calibration losses
 * on candidate 19. Use the two preceding pairs to establish the fit. */
static void afterIdle(void)
{
    struct BitmeadowClock c = {0};
    const struct BitmeadowSample samples[] = {
        {82712259716,82712289599,82712296001,1798250485945748224},
        {92942678364,92942694153,92942698229,1798250496176517696},
        {100061541653,100061691469,100061695532,1798250503295768480},
        {127143778824,127143803260,127143843297,1798250530378853664},
        {136404967381,136404991993,136404996332,1798250539640369664},
        {145676113305,145676225608,145676245254,1798250548911940320}
    };
    const BitmeadowNs triggers[][2] = {
        {1798250503304208512,100070174087}, {1798250504312541824,101078478755},
        {1798250548920875168,145685205961}, {1798250549920875168,146685196859}
    };
    assert(bitmeadowAperture(samples[2]) == 8126);
    assert(bitmeadowAperture(samples[5]) == 39292);
    for (unsigned int i = 0; i < 2; i++) {
        c = (struct BitmeadowClock){0};
        assert(bitmeadowCalibrate(&c, samples[3*i]) == BITMEADOW_CAL_FIRST);
        assert(bitmeadowCalibrate(&c, samples[3*i+1]) == BITMEADOW_CAL_FIT);
        assert(bitmeadowCalibrate(&c, samples[3*i+2]) == BITMEADOW_CAL_FIT);
        for (unsigned int j = 2*i; j < 2*i+2; j++) {
            struct BitmeadowProjection p = bitmeadowProject(&c, triggers[j][0], triggers[j][1]);
            assert(p.state == BITMEADOW_CLOCK_TRACKING && p.error <= 250000);
        }
    }
}

int main(void)
{
    exercise(0);
    {
        struct BitmeadowProjection p = {10000000, 25000, BITMEADOW_CLOCK_FUTURE};
        assert(!bitmeadowDeadlineValid(p, 1024999));
        assert(bitmeadowDeadlineValid(p, 1025000));
        assert(bitmeadowDeadlineValid(p, 9974999));
        assert(!bitmeadowDeadlineValid(p, 9975000));
        assert(!bitmeadowDeadlineValid(p, 10000000));
        assert(!bitmeadowDeadlineValid(p, 10025001));
        p.state = BITMEADOW_CLOCK_TRACKING;
        assert(!bitmeadowDeadlineValid(p, 1025000));
        p.state = BITMEADOW_CLOCK_DISCONTINUITY;
        assert(!bitmeadowDeadlineValid(p, 1025000));
    }
    exercise(36);
    exercise(-36);
    exercise(500);
    exercise(-500);
    reject();
    aperture();
    afterIdle();
    return 0;
}
