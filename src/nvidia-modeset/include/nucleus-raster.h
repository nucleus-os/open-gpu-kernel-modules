/* SPDX-License-Identifier: MIT */
#ifndef NUCLEUS_RASTER_H
#define NUCLEUS_RASTER_H

/* Validated raster timings count from VSYNC. Sample after line zero
 * where possible, always inside the inclusive blank interval. */
static inline unsigned int nvNucleusTriggerLine(unsigned int blankEnd)
{
    return blankEnd ? 1 : 0;
}

/* Preserve NVKMS truncation per line. Horizontal total is 16 bits. */
static inline unsigned long long nvNucleusActiveOffset(
    unsigned int blankEnd, unsigned int trigger, unsigned int horizontal,
    unsigned long long pixelHz)
{
    return (blankEnd + 1 - trigger) * (horizontal * 1000000000ULL / pixelHz);
}

/* Trace-only estimate between two fixed-mode RG writes. Zero means
 * unknown. Never feed this into a hardware counter or the timestamp fit.
 * Use rounded ns rather than multiplying a multi-second delta by pixel Hz.
 * With 16-bit totals the numerator fits u64. At >=1 ms per frame even
 * 20 s of rounding error is <=10 us, below the 1/32-frame rejection
 * threshold. These limits bound the console experiment, not oscillator
 * error. A whole-period slip cannot be detected from endpoints alone. */
struct NucleusRasterPoint {
    unsigned long long timer, hz;
    unsigned int ht, vt, head, line;
};

static inline unsigned int nucleusRasterPeriods(
    struct NucleusRasterPoint *last, struct NucleusRasterPoint now)
{
    const struct NucleusRasterPoint prev = *last;
    unsigned long long frame, delta, periods, expected, error;

    if (!now.timer || now.timer < prev.timer || !now.hz || now.hz > 10000000000ULL ||
        !now.ht || now.ht > 65535 || !now.vt || now.vt > 65535 ||
        now.line >= now.vt) {
        *last = (struct NucleusRasterPoint){0};
        return 0;
    }
    *last = now;
    if (!prev.timer || now.timer <= prev.timer || prev.head != now.head ||
        prev.line != now.line || prev.hz != now.hz || prev.ht != now.ht ||
        prev.vt != now.vt)
        return 0;

    frame = (1000000000ULL * now.ht * now.vt + now.hz / 2) / now.hz;
    delta = now.timer - prev.timer;
    if (frame < 1000000 || delta > 20000000000ULL)
        return 0;
    periods = (delta + frame / 2) / frame;
    expected = periods * frame;
    error = expected > delta ? expected - delta : delta - expected;
    return error <= frame / 32 ? (unsigned int)periods : 0;
}
#endif
