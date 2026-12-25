/* SPDX-License-Identifier: MIT */
#ifndef NUCLEUS_DISPLAY_H
#define NUCLEUS_DISPLAY_H

/* Internal observation transport. No pointers or image contents in the trace. */
enum nucleus_phase {
    NUCLEUS_IOCTL_ENTER = 1, NUCLEUS_IOCTL_EXIT,
    NUCLEUS_APPLY, NUCLEUS_PLANE, NUCLEUS_ARM, NUCLEUS_DISABLE,
    NUCLEUS_ACCEPT, NUCLEUS_REJECT, NUCLEUS_CALLBACK
};

struct nucleus_observation {
    unsigned int phase, gpu, head, layer, crtc, plane, fb, slot;
    int result;
    unsigned long long fence_context, fence_seqno;
};

int nvNucleusTraceEnabled(void);
void nvNucleusTrace(const struct nucleus_observation *obs, const void *slot);
#endif
