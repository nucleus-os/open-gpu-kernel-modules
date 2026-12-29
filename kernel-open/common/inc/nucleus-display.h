/* SPDX-License-Identifier: MIT */
#ifndef NUCLEUS_DISPLAY_H
#define NUCLEUS_DISPLAY_H
#include "nucleus-notifier.h"

/* One sample of the raster semaphore, before conversion to monotonic time. */
struct nucleus_raster {
    unsigned int gpu, head, htotal, vtotal;
    unsigned int vrr, qualified_clock;
    unsigned long long raster_timer, active_raw_ns, clock_error_ns;
    unsigned long long pixel_hz, to_active_ns;
};

#define NUCLEUS_HEADS 4
/* Protected by nucleus_mapping_lock. The caller must unwatch before
 * reclaiming storage. A callback may only copy evidence and wake work. */
struct nucleus_watch {
    void (*notify)(struct nucleus_watch *, unsigned long long begun,
                   const struct nucleus_raster *);
};
void nvNucleusUnwatch(struct nucleus_watch *watch);

/* Embedded in the KAPI device. Revoke drains callbacks before unmap. */
struct nucleus_mapping {
    struct nucleus_mapping *next;
    const unsigned char *primary;
    unsigned int gpu, heads, head_stride, slot_stride;
    struct nucleus_slot slots[NUCLEUS_HEADS][2];
};

void nvNucleusBind(struct nucleus_mapping *map, unsigned int head, unsigned int slot,
                   struct nucleus_watch *watch, int enabled);
void nvNucleusResolve(struct nucleus_mapping *map, unsigned int head,
                      struct nucleus_watch *watch, int ok);
void nvNucleusReset(struct nucleus_mapping *map);

void nvNucleusPublish(struct nucleus_mapping *map);
void nvNucleusRevoke(struct nucleus_mapping *map);
unsigned long long nvNucleusRawNs(void);
void nvNucleusRaster(const struct nucleus_raster *raster);
#endif
