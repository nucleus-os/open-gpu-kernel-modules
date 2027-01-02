/* SPDX-License-Identifier: MIT */
#ifndef BITMEADOW_DISPLAY_H
#define BITMEADOW_DISPLAY_H
#include "bitmeadow-notifier.h"

/* One sample of the raster semaphore, before conversion to monotonic time. */
struct bitmeadow_raster {
    unsigned int gpu, head, htotal, vtotal;
    unsigned int vrr, qualified_clock;
    unsigned long long raster_timer, active_raw_ns, clock_error_ns;
    unsigned long long pixel_hz, to_active_ns;
};

#define BITMEADOW_HEADS 4
/* Protected by bitmeadow_mapping_lock. The caller must unwatch before
 * reclaiming storage. A callback may only copy evidence and wake work. */
struct bitmeadow_watch {
    void (*notify)(struct bitmeadow_watch *, unsigned long long begun,
                   const struct bitmeadow_raster *);
};
void nvBitmeadowUnwatch(struct bitmeadow_watch *watch);

/* Embedded in the KAPI device. Revoke drains callbacks before unmap. */
struct bitmeadow_mapping {
    struct bitmeadow_mapping *next;
    const unsigned char *primary;
    unsigned int gpu, heads, head_stride, slot_stride;
    struct bitmeadow_slot slots[BITMEADOW_HEADS][2];
};

void nvBitmeadowBind(struct bitmeadow_mapping *map, unsigned int head, unsigned int slot,
                   struct bitmeadow_watch *watch, int enabled);
void nvBitmeadowResolve(struct bitmeadow_mapping *map, unsigned int head,
                      struct bitmeadow_watch *watch, int ok);
void nvBitmeadowReset(struct bitmeadow_mapping *map);

void nvBitmeadowPublish(struct bitmeadow_mapping *map);
void nvBitmeadowRevoke(struct bitmeadow_mapping *map);
unsigned long long nvBitmeadowRawNs(void);
void nvBitmeadowRaster(const struct bitmeadow_raster *raster);
#endif
