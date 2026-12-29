/* SPDX-License-Identifier: MIT */
#ifndef NUCLEUS_NOTIFIER_H
#define NUCLEUS_NOTIFIER_H

/* Image ABI 1. Require a fresh start in this raster's blanking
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

/* The watch belongs to a reserved DRM ticket until unwatch. The two
 * primary notifier slots alternate independently on each head. */
struct nucleus_slot {
    struct nucleus_watch *watch;
    unsigned long long baseline;
    int accepted;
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
                               struct nucleus_watch *watch,
                               const unsigned int w[6])
{
    *slot = (struct nucleus_slot){ .watch = watch, .baseline = nucleusTimer(w, 2) };
}

static inline void nucleusResolve(struct nucleus_slot *slot,
                                  struct nucleus_watch *watch, int success)
{
    if (slot->watch != watch || !watch)
        return;
    if (success && slot->baseline)
        slot->accepted = 1;
    else
        *slot = (struct nucleus_slot){0};
}

/* Deliver exactly one fresh BEGUN. A fresh FINISHED retires the watch
 * without manufacturing a start, even if a delayed read follows. */
static inline unsigned long long nucleusObserve(struct nucleus_slot *slot,
                                               const unsigned int w[6])
{
    unsigned long long begun;
    if (!slot->accepted)
        return 0;
    begun = nucleusTimer(w, 1);
    if (begun <= slot->baseline && nucleusTimer(w, 2) <= slot->baseline)
        return 0;
    *slot = (struct nucleus_slot){0};
    return begun;
}
#endif
