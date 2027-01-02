/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdbool.h>
#include "../kernel-open/nvidia-drm/nvidia-drm-plane-lut.h"

int main(void)
{
    /* Disable cleared the layer. A detached edit removed its blob. The
     * next transaction inherited a surface but no change flag. */
    assert(nv_drm_plane_lut_action(true, false, false, true, false) ==
           NV_DRM_LUT_DISABLE);

    /* Replacing a blob while detached must also replace its cached data.
     * Adding one while detached has no previous surface to trigger a bind. */
    assert(nv_drm_plane_lut_action(true, false, true, true, false) ==
           NV_DRM_LUT_BUILD);
    assert(nv_drm_plane_lut_action(true, false, true, false, false) ==
           NV_DRM_LUT_BUILD);

    /* A different CRTC may have a different degamma ramp. */
    assert(nv_drm_plane_lut_action(true, false, true, true, true) ==
           NV_DRM_LUT_BUILD);
    assert(nv_drm_plane_lut_action(true, false, false, false, true) ==
           NV_DRM_LUT_DISABLE);

    /* Continuous binding: ordinary frame updates retain existing state.
     * Color edits and inconsistent cache state must be propagated. */
    assert(nv_drm_plane_lut_action(false, false, true, true, true) ==
           NV_DRM_LUT_RETAIN);
    assert(nv_drm_plane_lut_action(false, false, false, false, false) ==
           NV_DRM_LUT_RETAIN);
    assert(nv_drm_plane_lut_action(false, true, true, true, true) ==
           NV_DRM_LUT_BUILD);
    assert(nv_drm_plane_lut_action(false, true, false, true, true) ==
           NV_DRM_LUT_DISABLE);
    assert(nv_drm_plane_lut_action(false, false, true, false, true) ==
           NV_DRM_LUT_BUILD);
    assert(nv_drm_plane_lut_action(false, false, true, true, false) ==
           NV_DRM_LUT_BUILD);
    return 0;
}
