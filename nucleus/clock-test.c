/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/nvidia-modeset/include/nucleus-clock.h"

static struct NucleusSample sample(NucleusNs cpu, NucleusNs gpu)
{
    return (struct NucleusSample){cpu - 10000, cpu, cpu + 10000, gpu};
}

static void exercise(int ppm)
{
    const NucleusNs cpu = 70000000000ULL, gpu = 1798227612075894304ULL;
    const NucleusNs second = 1000000000, tick = 1000000000 + ppm * 1000;
    struct NucleusClock c = {0};
    struct NucleusProjection p;

    assert(nucleusProject(&c, gpu, cpu).state == NUCLEUS_CLOCK_INVALID);
    assert(nucleusCalibrate(&c, sample(cpu, gpu)) == NUCLEUS_CAL_FIRST);
    assert(nucleusProject(&c, gpu, cpu+20000).state == NUCLEUS_CLOCK_WARMING);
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
    p = nucleusProject(&c, gpu+2*tick-tick/100, cpu+2*second+20000);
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
    b.after += 90000;
    assert(nucleusCalibrate(&c, b) == NUCLEUS_CAL_APERTURE);
    assert(!c.anchor.gpu);
    b.after = b.cpu-1;
    assert(nucleusCalibrate(&c, b) == NUCLEUS_CAL_BRACKET);
    assert(!c.anchor.gpu);
    a.before = a.cpu-90000;
    b.after = b.cpu+90000;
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
    exercise(36);
    exercise(-36);
    exercise(500);
    exercise(-500);
    reject();
    return 0;
}
