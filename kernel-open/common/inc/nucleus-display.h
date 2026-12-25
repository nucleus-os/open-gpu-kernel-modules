/* SPDX-License-Identifier: MIT */
#ifndef NUCLEUS_DISPLAY_H
#define NUCLEUS_DISPLAY_H

/* Internal observation transport. No pointers or image contents in the trace. */
enum nucleus_phase {
    NUCLEUS_IOCTL_ENTER = 1, NUCLEUS_IOCTL_EXIT,
    NUCLEUS_APPLY, NUCLEUS_PLANE, NUCLEUS_ARM, NUCLEUS_DISABLE,
    NUCLEUS_ACCEPT, NUCLEUS_REJECT, NUCLEUS_CALLBACK,
    NUCLEUS_PEER, NUCLEUS_RASTER
};

struct nucleus_observation {
    unsigned int phase, gpu, head, layer, crtc, plane, fb, slot;
    int result;
    unsigned long long fence_context, fence_seqno;
    unsigned long long raster_timer, active_raw_ns;
};

/* Embedded in the KAPI device. Only the Linux trace provider traverses
 * this chain. A raster callback has a GPU and head, no KAPI device. */
struct nucleus_mapping {
    struct nucleus_mapping *next;
    const unsigned char *primary;
    unsigned int gpu, heads, head_stride, slot_stride;
};

void nvNucleusPublish(struct nucleus_mapping *map);
void nvNucleusRevoke(struct nucleus_mapping *map);
void nvNucleusRaster(unsigned int gpu, unsigned int head,
                     unsigned long long timer, unsigned long long active);
int nvNucleusTraceEnabled(void);
void nvNucleusTrace(const struct nucleus_observation *obs, const void *slot);
#endif
