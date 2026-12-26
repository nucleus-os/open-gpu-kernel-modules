/* SPDX-License-Identifier: MIT */
#ifndef NUCLEUS_NOTIFIER_H
#define NUCLEUS_NOTIFIER_H

/* Probe 7 only. Alternate controls with a sweep around the measured
 * BEGUN phase (21,344-21,376 ns before the line-one semaphore).
 * Never derive the target from the arrival of the tested flip. */
#define NUCLEUS_SWEEP_PAIRS 18U
struct nucleus_sweep {
    unsigned int next;
    unsigned long long control, raster;
};

static inline void nucleusSweepRaster(struct nucleus_sweep *s,
                                      unsigned long long raster)
{
    if ((s->next & 1) && s->next < 2 * NUCLEUS_SWEEP_PAIRS &&
        s->control && !s->raster && raster > s->control)
        s->raster = raster;
}

/* Zero is an untimed control, 1 programs the window, 2 is already
 * expired and -1 means missing or inconsistent timing. Keep the original
 * threshold for analysis even when it has expired. All times are PTIMER. */
static inline int nucleusSweepStep(struct nucleus_sweep *s,
                                  unsigned long long gpu,
                                  unsigned long long *threshold)
{
    static const int offsets[] = {
        -500000, 500000, -100000, 100000, -20000, 20000, -2000, 2000
    };
    const unsigned long long period = 8333333ULL;
    unsigned int pair = s->next / 2;
    unsigned long long delta;

    *threshold = 0;
    if (s->next > 2 * NUCLEUS_SWEEP_PAIRS)
        return -1;
    if (!(s->next++ & 1)) {
        s->control = gpu;
        s->raster = 0;
        return gpu ? 0 : -1;
    }
    if (!gpu || !s->raster || s->raster > gpu ||
        s->raster - s->control > period + 100000)
        return -1;
    delta = 8333333 - 21360 + offsets[pair % 8];
    if (s->raster > ~0ULL - delta)
        return -1;
    *threshold = s->raster + delta;
    return *threshold > gpu ? 1 : 2;
}

/* Shadow ABI 1. Require a fresh start in this raster's blanking
 * interval. A delayed read of an older start cannot date this image. */
enum nucleus_status {
    NUCLEUS_SAMPLE = 1, NUCLEUS_NO_START, NUCLEUS_LAYOUT,
    NUCLEUS_APPLY_FAILED, NUCLEUS_RASTER_MISS, NUCLEUS_NO_CLOCK
};

static inline int nucleusInBlank(unsigned long long start,
                                unsigned long long raster,
                                unsigned long long to_active,
                                unsigned long long blank)
{
    unsigned long long active = raster + to_active;
    return start && raster && active >= raster && to_active < blank &&
           start <= active && active - start < blank;
}

/* Per-layer hardware evidence. No slot stores a pointer to an image, fence
 * or DRM event. A later arm of the other slot does not end this one. */
struct nucleus_slot {
    unsigned long long id, baseline, begun;
    unsigned int fb, accepted;
};

enum nucleus_slot_change {
    NUCLEUS_CONFLICT = -1,
    NUCLEUS_UNCHANGED = 0,
    NUCLEUS_BOUND,
    NUCLEUS_BEGUN,
    NUCLEUS_CONFIRMED,
    NUCLEUS_UNRESOLVED
};

static inline unsigned long long nucleusTimer(const unsigned int w[6],
                                             unsigned int status)
{
    if (w[0] != w[3] || w[1] != w[4] || w[2] != w[5] ||
        w[0] >> 30 != status || w[1] == 1 || !w[2])
        return 0;
    return ((unsigned long long)w[2] << 32) | w[1];
}

static inline void nucleusBind(struct nucleus_slot *slot,
                               unsigned long long id, unsigned int fb,
                               const unsigned int w[6])
{
    *slot = (struct nucleus_slot){ .id = id, .fb = fb,
                                  .baseline = nucleusTimer(w, 2) };
}

static inline void nucleusResolve(struct nucleus_slot *slot,
                                  unsigned long long id, int success)
{
    if (slot->id != id || !id)
        return;
    if (success && slot->baseline && slot->fb)
        slot->accepted = 1;
    else
        *slot = (struct nucleus_slot){0};
}

/* A FINISHED sample never manufactures a start. Require a separate BEGUN
 * observation for this accepted generation. An inconsistent timer ends it. */
static inline int nucleusObserve(struct nucleus_slot *slot,
                                 const unsigned int w[6])
{
    unsigned long long timer;
    if (!slot->accepted)
        return NUCLEUS_UNCHANGED;
    timer = nucleusTimer(w, 1);
    if (timer > slot->baseline) {
        if (!slot->begun) {
            slot->begun = timer;
            return NUCLEUS_BEGUN;
        }
        if (timer != slot->begun) {
            slot->accepted = 0;
            return NUCLEUS_CONFLICT;
        }
    }
    timer = nucleusTimer(w, 2);
    if (timer <= slot->baseline)
        return NUCLEUS_UNCHANGED;
    slot->accepted = 0;
    if (!slot->begun)
        return NUCLEUS_UNRESOLVED;
    return timer == slot->begun ? NUCLEUS_CONFIRMED : NUCLEUS_CONFLICT;
}
#endif
