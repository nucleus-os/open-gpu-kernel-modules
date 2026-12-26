/* SPDX-License-Identifier: MIT */
#ifndef NUCLEUS_CLOCK_H
#define NUCLEUS_CLOCK_H

/* One clock per NVKMS device, serialized by the NVKMS lock. All units ns.
 * RM returns a raw CPU sample bracketed by the outer control call.
 * Keep a separate baseline so closely spaced head changes can re-anchor
 * the mapping without fitting a rate to two almost simultaneous samples. */
typedef unsigned long long NucleusNs;
struct NucleusSample {
    NucleusNs before, cpu, after, gpu;
};

struct NucleusClock {
    struct NucleusSample anchor, baseline;
    NucleusNs gpuSpan, cpuSpan, spanError;
};

/* Phase 13 reports the action taken on the sample, independently of
 * the validity of any subsequent raster projection (phase 11). */
enum NucleusCalibration {
    NUCLEUS_CAL_TEARDOWN = 1,
    NUCLEUS_CAL_MISSING,
    NUCLEUS_CAL_BRACKET,
    NUCLEUS_CAL_APERTURE,
    NUCLEUS_CAL_FIRST,
    NUCLEUS_CAL_NONMONOTONIC,
    NUCLEUS_CAL_HISTORY,
    NUCLEUS_CAL_STEP,
    NUCLEUS_CAL_DRIFT,
    NUCLEUS_CAL_RATE,
    NUCLEUS_CAL_REANCHOR,
    NUCLEUS_CAL_FIT,
    NUCLEUS_CAL_DISCONTINUITY
};

enum NucleusClockState {
    NUCLEUS_CLOCK_INVALID = 1,
    NUCLEUS_CLOCK_WARMING,
    NUCLEUS_CLOCK_EXPIRED,
    NUCLEUS_CLOCK_UNCERTAIN,
    NUCLEUS_CLOCK_DISCONTINUITY,
    NUCLEUS_CLOCK_FUTURE,
    NUCLEUS_CLOCK_TRACKING
};

struct NucleusProjection {
    NucleusNs raw, error;
    enum NucleusClockState state;
};

#define NUCLEUS_FIT_NS 2000000000ULL
#define NUCLEUS_HISTORY_NS 30000000000ULL

static inline NucleusNs nucleusDistance(NucleusNs a, NucleusNs b)
{
    return a >= b ? a - b : b - a;
}

/* 620.85.02 PLATFORM_API on the CPU, subdevice_ctrl_timer_kernel.c:
 * RM brackets three PTIMER reads with four raw CPU samples, selects
 * the shortest interval and returns its midpoint rounded down. If its
 * width is w, then 3*w <= outer, floor(w/2) <= left and ceil(w/2) <=
 * right. Preemption outside that interval must not date the GPU read.
 * Call only after checking the outer bracket. */
static inline NucleusNs nucleusAperture(struct NucleusSample s)
{
    NucleusNs left = s.cpu - s.before, right = s.after - s.cpu;
    NucleusNs width = (s.after - s.before) / 3;
    if (left < width / 2)
        width = 2 * left + 1;
    if (right < (width + 1) / 2)
        width = 2 * right;
    return width;
}

static inline NucleusNs nucleusRadius(struct NucleusSample s)
{
    return (nucleusAperture(s) + 1) / 2;
}

/* The aperture and rate limits are qualification policy, not measured
 * accuracy. A failed query cannot extend a previous calibration's life. */
static inline enum NucleusCalibration nucleusCalibrate(
    struct NucleusClock *c, struct NucleusSample s)
{
    struct NucleusSample a = c->anchor, b = c->baseline;
    NucleusNs dc, dg, error;
    enum NucleusCalibration reason;

    reason = NUCLEUS_CAL_MISSING;
    if (!s.gpu || !s.before)
        goto invalidate;
    reason = NUCLEUS_CAL_BRACKET;
    if (s.cpu < s.before || s.cpu > s.after)
        goto invalidate;
    reason = NUCLEUS_CAL_APERTURE;
    /* Never admit a control call spanning the entire raster freshness
     * horizon, even if the midpoint happens to be close to one edge. */
    if (s.after - s.before >= 100000000ULL || nucleusAperture(s) > 100000)
        goto invalidate;
    reason = NUCLEUS_CAL_FIRST;
    if (!a.gpu)
        goto restart;
    reason = NUCLEUS_CAL_NONMONOTONIC;
    if (s.cpu <= a.cpu || s.gpu <= a.gpu)
        goto restart;
    reason = NUCLEUS_CAL_HISTORY;
    if (s.cpu - b.cpu > NUCLEUS_HISTORY_NS)
        goto restart;

    dc = s.cpu - a.cpu;
    dg = s.gpu - a.gpu;
    error = nucleusRadius(s) + nucleusRadius(a);
    /* Reject steps even on short re-anchors. Limit frequency skew to
     * 500 ppm plus the uncertainty of the two observations. */
    reason = NUCLEUS_CAL_STEP;
    if (nucleusDistance(dc, dg) > dc / 2000 + error)
        goto restart;
    if (c->gpuSpan) {
        NucleusNs change = nucleusDistance(c->gpuSpan, c->cpuSpan);
        NucleusNs correction = dg * change / c->gpuSpan;
        NucleusNs predicted = c->gpuSpan > c->cpuSpan ?
                              dg - correction : dg + correction;
        reason = NUCLEUS_CAL_DRIFT;
        if (nucleusDistance(predicted, dc) >
            error + dg * c->spanError / c->gpuSpan + dg / 200000 + 2)
            goto restart;
    }
    c->anchor = s;
    dc = s.cpu - b.cpu;
    if (dc < NUCLEUS_FIT_NS)
        return NUCLEUS_CAL_REANCHOR;

    dg = s.gpu - b.gpu;
    error = nucleusRadius(s) + nucleusRadius(b);
    reason = NUCLEUS_CAL_RATE;
    if (nucleusDistance(dc, dg) > dc / 2000 + error)
        goto restart;
    c->gpuSpan = dg;
    c->cpuSpan = dc;
    c->spanError = error;
    c->baseline = s;
    return NUCLEUS_CAL_FIT;

restart:
    *c = (struct NucleusClock){ .anchor = s, .baseline = s };
    return reason;
invalidate:
    *c = (struct NucleusClock){0};
    return reason;
}

/* Scale only the difference from unity. At most 30 s times 15.2 ms
 * fits in 64 bits. Do not multiply epoch timestamps or use FP in kernel.
 * An interrupt may have been queued just before a calibration refresh. */
static inline struct NucleusProjection nucleusProject(
    const struct NucleusClock *c, NucleusNs gpu, NucleusNs now)
{
    struct NucleusSample a = c->anchor;
    struct NucleusProjection p = { .state = NUCLEUS_CLOCK_INVALID };
    NucleusNs delta, correction, elapsed;

    if (!a.gpu || !gpu || now < a.after)
        return p;
    if (now - a.cpu > 12000000000ULL) {
        p.state = NUCLEUS_CLOCK_EXPIRED;
        return p;
    }
    if (!c->gpuSpan) {
        p.state = NUCLEUS_CLOCK_WARMING;
        return p;
    }
    delta = nucleusDistance(gpu, a.gpu);
    p.state = NUCLEUS_CLOCK_DISCONTINUITY;
    if (delta > NUCLEUS_HISTORY_NS)
        return p;
    correction = delta * nucleusDistance(c->gpuSpan, c->cpuSpan) / c->gpuSpan;
    elapsed = c->gpuSpan > c->cpuSpan ? delta - correction : delta + correction;
    if (gpu < a.gpu ? elapsed >= a.cpu : elapsed > ~0ULL - a.cpu)
        return p;
    p.raw = gpu < a.gpu ? a.cpu - elapsed : a.cpu + elapsed;
    /* Conditional envelope: anchor radius, rate fit, 5 ppm unmodelled
     * drift and integer rounding. It excludes raster and panel latency. */
    p.error = nucleusRadius(a) + delta * c->spanError / c->gpuSpan +
              delta / 200000 + 3;
    if (nucleusDistance(now, p.raw) > 100000000ULL)
        return p;
    if (p.error > 250000)
        p.state = NUCLEUS_CLOCK_UNCERTAIN;
    else if (p.raw > now)
        p.state = NUCLEUS_CLOCK_FUTURE;
    else
        p.state = NUCLEUS_CLOCK_TRACKING;
    return p;
}
/* Probe 7. Only program a bounded, unambiguously future request.
 * Preserve the exact GPU threshold. Do not round it to the CPU estimate. */
static inline int nucleusDeadline(struct NucleusProjection p, NucleusNs now)
{
    if (p.state != NUCLEUS_CLOCK_FUTURE && p.state != NUCLEUS_CLOCK_TRACKING)
        return -1;
    if (nucleusDistance(p.raw, now) <= p.error)
        return 3;
    if (p.raw < now)
        return 2;
    return p.raw - now <= 9000000 ? 1 : -1;
}
#endif
