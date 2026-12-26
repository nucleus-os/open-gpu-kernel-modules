/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/nvidia-modeset/include/nucleus-clock.h"

static struct NucleusSample sample(NucleusNs cpu, NucleusNs gpu)
{
    /* Symmetric outer window with a 10 us radius bound. */
    return (struct NucleusSample){cpu - 30000, cpu, cpu + 30000, gpu};
}

static void exercise(int ppm)
{
    const NucleusNs cpu = 70000000000ULL, gpu = 1798227612075894304ULL;
    const NucleusNs second = 1000000000, tick = 1000000000 + ppm * 1000;
    struct NucleusClock c = {0};
    struct NucleusProjection p;

    assert(nucleusProject(&c, gpu, cpu).state == NUCLEUS_CLOCK_INVALID);
    assert(nucleusCalibrate(&c, sample(cpu, gpu)) == NUCLEUS_CAL_FIRST);
    assert(nucleusProject(&c, gpu, cpu+30000).state == NUCLEUS_CLOCK_WARMING);
    assert(nucleusCalibrate(&c, sample(cpu+second, gpu+tick)) == NUCLEUS_CAL_REANCHOR);
    assert(c.gpuSpan == 0);
    assert(nucleusCalibrate(&c, sample(cpu+2*second, gpu+2*tick)) == NUCLEUS_CAL_FIT);
    assert(c.gpuSpan == 2*tick);
    p = nucleusProject(&c, gpu+12*tick, cpu+12*second+20000);
    assert(p.state == NUCLEUS_CLOCK_TRACKING && p.raw == cpu+12*second);
    assert(p.error == 10000+100000+10*tick/200000+3);
    assert(nucleusProject(&c, gpu+3*tick, cpu+3*second-1).state == NUCLEUS_CLOCK_FUTURE);
    assert(nucleusProject(&c, gpu+15*tick, cpu+15*second).state == NUCLEUS_CLOCK_EXPIRED);
    assert(nucleusProject(&c, 1, cpu+3*second).state == NUCLEUS_CLOCK_DISCONTINUITY);
    assert(nucleusProject(&c, ~0ULL, cpu+3*second).state == NUCLEUS_CLOCK_DISCONTINUITY);
    /* A queued interrupt slightly before the latest observation. */
    p = nucleusProject(&c, gpu+2*tick-tick/100, cpu+2*second+30000);
    assert(p.state == NUCLEUS_CLOCK_TRACKING && p.raw == cpu+2*second-second/100);
    nucleusCalibrate(&c, sample(cpu+3*second, gpu+3*tick));
    assert(c.gpuSpan == 2*tick && c.anchor.cpu == cpu+3*second);
    nucleusCalibrate(&c, sample(cpu+32*second, gpu+32*tick));
    assert(c.gpuSpan == 30*tick);
    assert(nucleusCalibrate(&c, sample(cpu+63*second, gpu+63*tick)) == NUCLEUS_CAL_HISTORY);
    assert(!c.gpuSpan && c.anchor.cpu == cpu+63*second);
}

static void reject(void)
{
    struct NucleusClock c = {0};
    struct NucleusSample a = sample(10000000000, 10000000000);
    struct NucleusSample b = sample(12000000000, 12000000000);
    nucleusCalibrate(&c, a);
    nucleusCalibrate(&c, b);
    assert(nucleusCalibrate(&c, sample(14000000000, 14000200000)) == NUCLEUS_CAL_DRIFT);
    assert(!c.gpuSpan); /* implausible change from a stable rate */
    assert(nucleusCalibrate(&c, sample(16000000000, 100)) == NUCLEUS_CAL_NONMONOTONIC);
    assert(!c.gpuSpan && c.anchor.gpu == 100);
    assert(nucleusCalibrate(&c, sample(18000000000, 2010000100)) == NUCLEUS_CAL_STEP);
    assert(!c.gpuSpan);
    nucleusCalibrate(&c, a);
    assert(!c.gpuSpan && c.anchor.cpu == a.cpu);
    b.before = b.cpu-150002;
    b.after = b.cpu+150002;
    assert(nucleusCalibrate(&c, b) == NUCLEUS_CAL_APERTURE);
    assert(!c.anchor.gpu);
    b.after = b.cpu-1;
    assert(nucleusCalibrate(&c, b) == NUCLEUS_CAL_BRACKET);
    assert(!c.anchor.gpu);
    a.before = a.cpu-150000;
    a.after = a.cpu+150000;
    b.after = b.cpu+149998;
    nucleusCalibrate(&c, a);
    nucleusCalibrate(&c, b);
    assert(nucleusProject(&c, 22000000000, 22000020000).state == NUCLEUS_CLOCK_UNCERTAIN);
    assert(nucleusCalibrate(&c, (struct NucleusSample){0}) == NUCLEUS_CAL_MISSING);
    assert(!c.anchor.gpu && !c.gpuSpan);
    assert(nucleusCalibrate(&c, a) == NUCLEUS_CAL_FIRST);
    assert(nucleusCalibrate(&c, b) == NUCLEUS_CAL_FIT);

    /* Both adjacent steps fit within their aperture allowances, but
     * accumulated skew exceeds the full baseline's uncertainty. */
    c = (struct NucleusClock){0};
    nucleusCalibrate(&c, sample(10000000000, 10000000000));
    assert(nucleusCalibrate(&c, sample(11000000000, 11000515000)) == NUCLEUS_CAL_REANCHOR);
    assert(nucleusCalibrate(&c, sample(12000000000, 12001030000)) == NUCLEUS_CAL_RATE);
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
        struct NucleusSample s = {
            100 - before, start + w / 2, 100 + x + y + z + after, 1
        };
        assert(nucleusAperture(s) >= w);
        assert(nucleusRadius(s) >= s.cpu - start);
        assert(nucleusRadius(s) >= start + w - s.cpu);
    }
    struct NucleusClock c = {0};
    struct NucleusSample s = {1, 150001, 300001, 100};
    assert(nucleusAperture(s) == 100000);
    assert(nucleusCalibrate(&c, s) == NUCLEUS_CAL_FIRST);
    s.after += 3;
    assert(nucleusCalibrate(&c, s) == NUCLEUS_CAL_APERTURE);
    assert(!c.anchor.gpu);
    s.cpu = s.before + 10;
    s.after = s.before + 100000000;
    assert(nucleusCalibrate(&c, s) == NUCLEUS_CAL_APERTURE);
}

/* Actual RM samples and trigger reads from the two calibration losses
 * on candidate 19. Use the two preceding pairs to establish the fit. */
static void afterIdle(void)
{
    struct NucleusClock c = {0};
    const struct NucleusSample samples[] = {
        {82712259716,82712289599,82712296001,1798250485945748224},
        {92942678364,92942694153,92942698229,1798250496176517696},
        {100061541653,100061691469,100061695532,1798250503295768480},
        {127143778824,127143803260,127143843297,1798250530378853664},
        {136404967381,136404991993,136404996332,1798250539640369664},
        {145676113305,145676225608,145676245254,1798250548911940320}
    };
    const NucleusNs triggers[][2] = {
        {1798250503304208512,100070174087}, {1798250504312541824,101078478755},
        {1798250548920875168,145685205961}, {1798250549920875168,146685196859}
    };
    assert(nucleusAperture(samples[2]) == 8126);
    assert(nucleusAperture(samples[5]) == 39292);
    for (unsigned int i = 0; i < 2; i++) {
        c = (struct NucleusClock){0};
        assert(nucleusCalibrate(&c, samples[3*i]) == NUCLEUS_CAL_FIRST);
        assert(nucleusCalibrate(&c, samples[3*i+1]) == NUCLEUS_CAL_FIT);
        assert(nucleusCalibrate(&c, samples[3*i+2]) == NUCLEUS_CAL_FIT);
        for (unsigned int j = 2*i; j < 2*i+2; j++) {
            struct NucleusProjection p = nucleusProject(&c, triggers[j][0], triggers[j][1]);
            assert(p.state == NUCLEUS_CLOCK_TRACKING && p.error <= 250000);
        }
    }
}

/* Replay one continuous device stream in callback order. */
static int replay(void)
{
    struct NucleusSample s, last = {0};
    struct NucleusClock c = {0};
    NucleusNs gpu, now;
    int n, count = 0;
    while ((n = scanf("%llu,%llu,%llu,%llu,%llu,%llu", &s.before, &s.cpu,
                      &s.after, &s.gpu, &gpu, &now)) == 6) {
        if (s.before != last.before) {
            nucleusCalibrate(&c, s);
            last = s;
        }
        struct NucleusProjection p = nucleusProject(&c, gpu, now);
        printf("%u,%llu,%llu,%llu,%llu\n", p.state, p.raw, p.error, c.gpuSpan, c.cpuSpan);
        if (p.state == NUCLEUS_CLOCK_DISCONTINUITY)
            c = (struct NucleusClock){0};
        ++count;
    }
    return n != EOF || !count;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1], "--replay"))
        return replay();
    exercise(0);
    {
        struct NucleusProjection p = {10000000, 25000, NUCLEUS_CLOCK_FUTURE};
        assert(nucleusDeadline(p, 999999) == -1);
        assert(nucleusDeadline(p, 1000000) == 1);
        assert(nucleusDeadline(p, 9974999) == 1);
        assert(nucleusDeadline(p, 9975000) == 3);
        assert(nucleusDeadline(p, 10025000) == 3);
        assert(nucleusDeadline(p, 10025001) == 2);
        p.state = NUCLEUS_CLOCK_TRACKING;
        assert(nucleusDeadline(p, 10025001) == 2);
        p.state = NUCLEUS_CLOCK_DISCONTINUITY;
        assert(nucleusDeadline(p, 10025001) == -1);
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
