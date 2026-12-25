/* SPDX-License-Identifier: MIT */
#ifndef NV_DRM_PLANE_LUT_H
#define NV_DRM_PLANE_LUT_H

enum nv_drm_plane_lut_action {
    NV_DRM_LUT_RETAIN,
    NV_DRM_LUT_DISABLE,
    NV_DRM_LUT_BUILD,
};

/*
 * Detached planes accept property edits without building NVKMS surfaces.
 * Duplication carries the surface but resets the transaction's change flags.
 * Only a continuous binding can reuse a table, even when both the old and
 * new requests need one. The new blob or CRTC may differ.
 */
static inline enum nv_drm_plane_lut_action
nv_drm_plane_lut_action(bool rebound, bool changed, bool requested,
                        bool cached, bool enabled)
{
    if (!rebound && !changed && requested == cached && requested == enabled) {
        return NV_DRM_LUT_RETAIN;
    }

    return requested ? NV_DRM_LUT_BUILD : NV_DRM_LUT_DISABLE;
}

#endif
