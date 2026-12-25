/* SPDX-License-Identifier: MIT */
#ifndef NVIDIA_DRM_CP_H
#define NVIDIA_DRM_CP_H

/* One latest NVKMS level per connector. The low bit requests a DRM
 * update. A reader of the level never acknowledges the notification.
 * The enum ranges from OFF (0) to FAILED (4), including both HDCP types.
 * The includer provides atomic_t and the NvKmsContentProtection enum. */
static inline void nv_drm_cp_publish(atomic_t *state, enum NvKmsContentProtection level)
{
    atomic_set(state, (level << 1) | 1);
}

static inline enum NvKmsContentProtection nv_drm_cp_level(const atomic_t *state)
{
    return atomic_read(state) >> 1;
}

/* A publication racing this exchange is either included in the snapshot
 * or leaves the next work item pending. OFF is a real notification. */
static inline bool nv_drm_cp_take(atomic_t *state, enum NvKmsContentProtection *level)
{
    int snapshot = atomic_fetch_andnot(1, state);

    *level = snapshot >> 1;
    return (snapshot & 1) != 0;
}
#endif
