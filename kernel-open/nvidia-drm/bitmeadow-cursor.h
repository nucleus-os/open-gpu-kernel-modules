/* SPDX-License-Identifier: MIT */
#ifndef BITMEADOW_CURSOR_H
#define BITMEADOW_CURSOR_H

/* Both the timed primary and any following move must keep the same
 * cursor storage and interpretation. Do not rely on the KAPI delta:
 * DRM deliberately marks every cursor surface as changed. */
static inline bool bitmeadow_same_cursor(const struct drm_plane_state *a,
                                       const struct drm_plane_state *b)
{
    return a->fb && a->fb == b->fb && a->crtc && a->crtc == b->crtc &&
           !b->fence && !b->fb_damage_clips &&
           a->src_x == b->src_x && a->src_y == b->src_y &&
           a->src_w == b->src_w && a->src_h == b->src_h &&
           a->crtc_w == b->crtc_w && a->crtc_h == b->crtc_h &&
           a->hotspot_x == b->hotspot_x && a->hotspot_y == b->hotspot_y &&
           a->alpha == b->alpha && a->pixel_blend_mode == b->pixel_blend_mode &&
           a->rotation == b->rotation && a->zpos == b->zpos &&
           a->normalized_zpos == b->normalized_zpos &&
           a->color_encoding == b->color_encoding && a->color_range == b->color_range &&
           a->color_pipeline == b->color_pipeline &&
           a->scaling_filter == b->scaling_filter;
}

#endif
