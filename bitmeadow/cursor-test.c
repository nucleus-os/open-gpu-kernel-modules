/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdbool.h>

/* Model only the cursor properties relevant to a store of its position. */
struct drm_plane_state {
    int fb, crtc, fence, fb_damage_clips;
    int src_x, src_y, src_w, src_h, crtc_x, crtc_y, crtc_w, crtc_h;
    int hotspot_x, hotspot_y, alpha, pixel_blend_mode, rotation;
    int zpos, normalized_zpos, color_encoding, color_range;
    int color_pipeline, scaling_filter;
};
#include "../kernel-open/nvidia-drm/bitmeadow-cursor.h"

int main(void)
{
    struct drm_plane_state old = { .fb = 1, .crtc = 2, .crtc_w = 64 };
    struct drm_plane_state move = old;
    move.crtc_x = -4;
    move.crtc_y = 72;
    assert(bitmeadow_same_cursor(&old, &move));
#define REJECT(field, value) do {                       \
    struct drm_plane_state changed = move;              \
    changed.field = (value);                            \
    assert(!bitmeadow_same_cursor(&old, &changed));       \
} while (0)
    REJECT(fb, 0);
    REJECT(fb, 3);
    REJECT(crtc, 1);
    REJECT(fence, 1);
    REJECT(fb_damage_clips, 1);
    REJECT(crtc_w, 32);
    REJECT(src_y, 3);
    REJECT(hotspot_x, 1);
    REJECT(alpha, 1);
    REJECT(pixel_blend_mode, 2);
    REJECT(color_pipeline, 1);
    REJECT(rotation, 2);
    REJECT(scaling_filter, 1);
    old.fb = move.fb = 0;
    assert(!bitmeadow_same_cursor(&old, &move));
}
