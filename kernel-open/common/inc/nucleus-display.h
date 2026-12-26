/* SPDX-License-Identifier: MIT */
#ifndef NUCLEUS_DISPLAY_H
#define NUCLEUS_DISPLAY_H
#include "nucleus-notifier.h"

/* Internal observation transport. No pointers or image contents in the trace. */
enum nucleus_phase {
    NUCLEUS_IOCTL_ENTER = 1, NUCLEUS_IOCTL_EXIT,
    NUCLEUS_APPLY, NUCLEUS_PLANE, NUCLEUS_ARM, NUCLEUS_DISABLE,
    NUCLEUS_ACCEPT, NUCLEUS_REJECT, NUCLEUS_CALLBACK,
    NUCLEUS_PEER, NUCLEUS_RASTER, NUCLEUS_DRM_VBLANK,
    NUCLEUS_CALIBRATION, NUCLEUS_REGISTRATION, NUCLEUS_PROBE_BEGIN,
    NUCLEUS_PROBE_SAMPLE, NUCLEUS_PROBE_END,
    NUCLEUS_CRC_ARMED, NUCLEUS_CRC_STOPPING,
    NUCLEUS_WORK_QUEUE, NUCLEUS_WORK_RUN, NUCLEUS_WORK_SOURCE,
    NUCLEUS_VBLANK_CLIENTS, NUCLEUS_RG_CLIENTS, NUCLEUS_RG_PROGRAM,
    NUCLEUS_SEM_CONTROL, NUCLEUS_SILENT_SAMPLE, NUCLEUS_LAYER_EVIDENCE,
    NUCLEUS_CRC_PROGRESS, NUCLEUS_CHECK, NUCLEUS_CHECKED,
    NUCLEUS_PREPARE, NUCLEUS_CURSOR_WRITE, NUCLEUS_THRESHOLD, NUCLEUS_WINDOW,
    NUCLEUS_RELEASE, NUCLEUS_PUT
};

enum nucleus_sem_action {
    NUCLEUS_SEM_REGISTER = 1, NUCLEUS_SEM_REFRESH, NUCLEUS_SEM_WAIT,
    NUCLEUS_SEM_RELEASE, NUCLEUS_SEM_ACCELERATE, NUCLEUS_SEM_REMOVE
};

enum nucleus_work_source {
    NUCLEUS_WORK_VBLANK = 1, NUCLEUS_WORK_RG, NUCLEUS_WORK_LINE,
    NUCLEUS_WORK_NONSTALL, NUCLEUS_WORK_FLIP
};

enum nucleus_probe {
    NUCLEUS_CRC = 1, NUCLEUS_RASTER_POSITION, NUCLEUS_POWER_STATS,
    NUCLEUS_RM_NORMAL, NUCLEUS_RM_LOW, NUCLEUS_SILENT, NUCLEUS_TIMED_CRC,
    NUCLEUS_SUBMISSION_CRC
};

struct nucleus_observation {
    unsigned int phase, gpu, head, layer, crtc, plane, fb, slot;
    int result;
    unsigned long long fence_context, fence_seqno;
    unsigned long long apply_id, layer_timer;
    unsigned long long raster_timer, active_raw_ns;
    unsigned int raster_periods;
    unsigned int trigger_line, blank_start, blank_end, htotal, vtotal;
    unsigned long long pixel_hz, to_active_ns;
    unsigned long long cal_gpu_ns, cal_cpu_raw_ns, cal_before_ns, cal_after_ns;
    unsigned long long gpu_span_ns, cpu_span_ns, clock_error_ns, projected_raw_ns;
    unsigned int clock_state, cal_reason;
    unsigned int qualified_clock;
    unsigned int drm_pipe, drm_frame_ns, drm_line_ns, drm_counter_mask;
    unsigned int drm_counter_hook, drm_inmodeset;
    unsigned long long drm_offered_ns, drm_before, drm_after, drm_stored_ns;
    unsigned long long drm_previous_ns;
    unsigned int drm_first, probe, sample_index, value_a, value_b, value_c;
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
                   const struct nucleus_observation *);
};
void nvNucleusUnwatch(struct nucleus_watch *watch);
struct nucleus_images {
    unsigned int fb[NUCLEUS_HEADS][NUCLEUS_LAYERS];
    struct nucleus_watch *watch[NUCLEUS_HEADS];
};

struct nucleus_release {
    unsigned long long id, birth, active, raster;
    unsigned int tid, lead;
};

struct nucleus_head {
    struct nucleus_release release;
    const void *config;
    const void *submitter;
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
unsigned long long nvNucleusPendingPrimary(unsigned int gpu, unsigned int head,
                                           unsigned int lead);
void nvNucleusCancelRelease(unsigned long long id);
int nvNucleusRelease(unsigned int gpu, struct nucleus_observation *obs);
void nvNucleusRaster(struct nucleus_observation *obs);
void nvNucleusPrimeCRC(unsigned int *first, unsigned int stride, unsigned int count);
int nvNucleusReadCRC(struct nucleus_observation *obs, const unsigned int *entry);
int nvNucleusTraceEnabled(void);
unsigned int nvNucleusTakeProbe(unsigned int gpu);
int nvNucleusTakeSilent(unsigned int gpu);
void nvNucleusTrace(const struct nucleus_observation *obs, const void *slot);
#endif
