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
#define NUCLEUS_LAYERS 8
/* Protected by nucleus_mapping_lock. The caller must unwatch before
 * reclaiming storage. A callback may only copy evidence and wake work. */
struct nucleus_watch {
    struct nucleus_watch *next;
    unsigned long long id;
    unsigned int head;
    void (*notify)(struct nucleus_watch *, unsigned long long begun,
                   const struct nucleus_raster *);
};
void nvNucleusUnwatch(struct nucleus_watch *watch);
struct nucleus_images {
    unsigned int fb[NUCLEUS_HEADS][NUCLEUS_LAYERS];
    struct nucleus_watch *watch[NUCLEUS_HEADS];
};

struct nucleus_head {
    const void *config;
    unsigned long long id;
    unsigned int fb[NUCLEUS_LAYERS];
    struct nucleus_slot slots[NUCLEUS_LAYERS][2];
};

/* Embedded in the KAPI device. The Linux provider serializes access.
 * The config address is only compared during the synchronous apply. */
struct nucleus_mapping {
    struct nucleus_mapping *next;
    const void *owner;
    const unsigned char *primary;
    unsigned int gpu, heads, head_stride, layer_stride, slot_stride;
    struct nucleus_head head[NUCLEUS_HEADS];
};

unsigned long long nvNucleusBegin(const void *owner, const void *config,
                                  unsigned int mask, const struct nucleus_images *images);
void nvNucleusEnd(const void *owner, const void *config, unsigned long long id, int ok);
void nvNucleusBind(struct nucleus_mapping *map, const void *config,
                   unsigned int head, unsigned int layer, unsigned int slot, int enabled);
void nvNucleusReset(struct nucleus_mapping *map);

void nvNucleusPublish(struct nucleus_mapping *map);
void nvNucleusRevoke(struct nucleus_mapping *map);
unsigned long long nvNucleusRawNs(void);
void nvNucleusRaster(const struct nucleus_raster *raster);
#endif
