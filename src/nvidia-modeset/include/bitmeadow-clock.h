/* SPDX-License-Identifier: MIT */
#ifndef BITMEADOW_CLOCK_H
#define BITMEADOW_CLOCK_H

/* One clock per NVKMS device, serialized by the NVKMS lock. All units ns.
 * RM returns a raw CPU sample bracketed by the outer control call.
 * Keep a separate baseline so closely spaced head changes can re-anchor
 * the mapping without fitting a rate to two almost simultaneous samples. */
typedef unsigned long long BitmeadowNs;
struct BitmeadowSample {
    BitmeadowNs before, cpu, after, gpu;
};

struct BitmeadowClock {
    struct BitmeadowSample anchor, baseline;
    BitmeadowNs gpuSpan, cpuSpan, spanError;
};

/* Calibration decisions are independent of subsequent projections. */
enum BitmeadowCalibration {
    BITMEADOW_CAL_MISSING,
    BITMEADOW_CAL_BRACKET,
    BITMEADOW_CAL_APERTURE,
    BITMEADOW_CAL_FIRST,
    BITMEADOW_CAL_NONMONOTONIC,
    BITMEADOW_CAL_HISTORY,
    BITMEADOW_CAL_STEP,
    BITMEADOW_CAL_DRIFT,
    BITMEADOW_CAL_RATE,
    BITMEADOW_CAL_REANCHOR,
    BITMEADOW_CAL_FIT,
};

enum BitmeadowClockState {
    BITMEADOW_CLOCK_INVALID = 1,
    BITMEADOW_CLOCK_WARMING,
    BITMEADOW_CLOCK_EXPIRED,
    BITMEADOW_CLOCK_UNCERTAIN,
    BITMEADOW_CLOCK_DISCONTINUITY,
    BITMEADOW_CLOCK_FUTURE,
    BITMEADOW_CLOCK_TRACKING
};

struct BitmeadowProjection {
    BitmeadowNs raw, error;
    enum BitmeadowClockState state;
};

#define BITMEADOW_FIT_NS 2000000000ULL
#define BITMEADOW_HISTORY_NS 30000000000ULL

static inline BitmeadowNs bitmeadowDistance(BitmeadowNs a, BitmeadowNs b)
{
    return a >= b ? a - b : b - a;
}

/* 620.85.02 PLATFORM_API on the CPU, subdevice_ctrl_timer_kernel.c:
 * RM brackets three PTIMER reads with four raw CPU samples, selects
 * the shortest interval and returns its midpoint rounded down. If its
 * width is w, then 3*w <= outer, floor(w/2) <= left and ceil(w/2) <=
 * right. Preemption outside that interval must not date the GPU read.
 * Call only after checking the outer bracket. */
static inline BitmeadowNs bitmeadowAperture(struct BitmeadowSample s)
{
    BitmeadowNs left = s.cpu - s.before, right = s.after - s.cpu;
    BitmeadowNs width = (s.after - s.before) / 3;
    if (left < width / 2)
        width = 2 * left + 1;
    if (right < (width + 1) / 2)
        width = 2 * right;
    return width;
}

static inline BitmeadowNs bitmeadowRadius(struct BitmeadowSample s)
{
    return (bitmeadowAperture(s) + 1) / 2;
}

/* The aperture and rate limits are qualification policy, not measured
 * accuracy. A failed query cannot extend a previous calibration's life. */
static inline enum BitmeadowCalibration bitmeadowCalibrate(
    struct BitmeadowClock *c, struct BitmeadowSample s)
{
    struct BitmeadowSample a = c->anchor, b = c->baseline;
    BitmeadowNs dc, dg, error;
    enum BitmeadowCalibration reason;

    reason = BITMEADOW_CAL_MISSING;
    if (!s.gpu || !s.before)
        goto invalidate;
    reason = BITMEADOW_CAL_BRACKET;
    if (s.cpu < s.before || s.cpu > s.after)
        goto invalidate;
    reason = BITMEADOW_CAL_APERTURE;
    /* Never admit a control call spanning the entire raster freshness
     * horizon, even if the midpoint happens to be close to one edge. */
    if (s.after - s.before >= 100000000ULL || bitmeadowAperture(s) > 100000)
        goto invalidate;
    reason = BITMEADOW_CAL_FIRST;
    if (!a.gpu)
        goto restart;
    reason = BITMEADOW_CAL_NONMONOTONIC;
    if (s.cpu <= a.cpu || s.gpu <= a.gpu)
        goto restart;
    reason = BITMEADOW_CAL_HISTORY;
    if (s.cpu - b.cpu > BITMEADOW_HISTORY_NS)
        goto restart;

    dc = s.cpu - a.cpu;
    dg = s.gpu - a.gpu;
    error = bitmeadowRadius(s) + bitmeadowRadius(a);
    /* Reject steps even on short re-anchors. Limit frequency skew to
     * 500 ppm plus the uncertainty of the two observations. */
    reason = BITMEADOW_CAL_STEP;
    if (bitmeadowDistance(dc, dg) > dc / 2000 + error)
        goto restart;
    if (c->gpuSpan) {
        BitmeadowNs change = bitmeadowDistance(c->gpuSpan, c->cpuSpan);
        BitmeadowNs correction = dg * change / c->gpuSpan;
        BitmeadowNs predicted = c->gpuSpan > c->cpuSpan ?
                              dg - correction : dg + correction;
        reason = BITMEADOW_CAL_DRIFT;
        if (bitmeadowDistance(predicted, dc) >
            error + dg * c->spanError / c->gpuSpan + dg / 200000 + 2)
            goto restart;
    }
    c->anchor = s;
    dc = s.cpu - b.cpu;
    if (dc < BITMEADOW_FIT_NS)
        return BITMEADOW_CAL_REANCHOR;

    dg = s.gpu - b.gpu;
    error = bitmeadowRadius(s) + bitmeadowRadius(b);
    reason = BITMEADOW_CAL_RATE;
    if (bitmeadowDistance(dc, dg) > dc / 2000 + error)
        goto restart;
    c->gpuSpan = dg;
    c->cpuSpan = dc;
    c->spanError = error;
    c->baseline = s;
    return BITMEADOW_CAL_FIT;

restart:
    *c = (struct BitmeadowClock){ .anchor = s, .baseline = s };
    return reason;
invalidate:
    *c = (struct BitmeadowClock){0};
    return reason;
}

/* Scale only the difference from unity. At most 30 s times 15.2 ms
 * fits in 64 bits. Do not multiply epoch timestamps or use FP in kernel.
 * An interrupt may have been queued just before a calibration refresh. */
static inline struct BitmeadowProjection bitmeadowProject(
    const struct BitmeadowClock *c, BitmeadowNs gpu, BitmeadowNs now)
{
    struct BitmeadowSample a = c->anchor;
    struct BitmeadowProjection p = { .state = BITMEADOW_CLOCK_INVALID };
    BitmeadowNs delta, correction, elapsed;

    if (!a.gpu || !gpu || now < a.after)
        return p;
    if (now - a.cpu > 12000000000ULL) {
        p.state = BITMEADOW_CLOCK_EXPIRED;
        return p;
    }
    if (!c->gpuSpan) {
        p.state = BITMEADOW_CLOCK_WARMING;
        return p;
    }
    delta = bitmeadowDistance(gpu, a.gpu);
    p.state = BITMEADOW_CLOCK_DISCONTINUITY;
    if (delta > BITMEADOW_HISTORY_NS)
        return p;
    correction = delta * bitmeadowDistance(c->gpuSpan, c->cpuSpan) / c->gpuSpan;
    elapsed = c->gpuSpan > c->cpuSpan ? delta - correction : delta + correction;
    if (gpu < a.gpu ? elapsed >= a.cpu : elapsed > ~0ULL - a.cpu)
        return p;
    p.raw = gpu < a.gpu ? a.cpu - elapsed : a.cpu + elapsed;
    /* Conditional envelope: anchor radius, rate fit, 5 ppm unmodelled
     * drift and integer rounding. It excludes raster and panel latency. */
    p.error = bitmeadowRadius(a) + delta * c->spanError / c->gpuSpan +
              delta / 200000 + 3;
    if (bitmeadowDistance(now, p.raw) > 100000000ULL)
        return p;
    if (p.error > 250000)
        p.state = BITMEADOW_CLOCK_UNCERTAIN;
    else if (p.raw > now)
        p.state = BITMEADOW_CLOCK_FUTURE;
    else
        p.state = BITMEADOW_CLOCK_TRACKING;
    return p;
}
/* Only program a bounded, unambiguously future GPU threshold. */
static inline int bitmeadowDeadlineValid(struct BitmeadowProjection p, BitmeadowNs now)
{
    return p.state == BITMEADOW_CLOCK_FUTURE && p.raw > now &&
           p.raw - now > p.error && p.error < 9000000 &&
           p.raw - now <= 9000000 - p.error;
}
#endif
