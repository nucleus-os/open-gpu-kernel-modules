/* SPDX-License-Identifier: MIT */
#undef TRACE_SYSTEM
#define TRACE_SYSTEM nucleus

#if !defined(NUCLEUS_TRACE_H) || defined(TRACE_HEADER_MULTI_READ)
#define NUCLEUS_TRACE_H
#include <linux/tracepoint.h>
#include "nucleus-display.h"

TRACE_EVENT(nucleus_display,
    TP_PROTO(const struct nucleus_observation *obs, const u32 *words),
    TP_ARGS(obs, words),
    TP_STRUCT__entry(
        __field(u64, mono_ns)
        __field(u32, phase)
        __field(u32, gpu)
        __field(u32, head)
        __field(u32, layer)
        __field(u32, crtc)
        __field(u32, plane)
        __field(u32, fb)
        __field(u32, slot)
        __field(int, result)
        __field(u64, fence_context)
        __field(u64, fence_seqno)
        __field(u64, apply_id)
        __field(u64, layer_timer)
        __field(u64, raster_timer)
        __field(u32, raster_periods)
        __field(u64, active_raw_ns)
        __field(u64, sample_raw_ns)
        __field(u32, trigger_line)
        __field(u32, blank_start)
        __field(u32, blank_end)
        __field(u32, htotal)
        __field(u32, vtotal)
        __field(u64, pixel_hz)
        __field(u64, to_active_ns)
        __field(u64, cal_gpu_ns)
        __field(u64, cal_cpu_raw_ns)
        __field(u64, cal_before_ns)
        __field(u64, cal_after_ns)
        __field(u64, gpu_span_ns)
        __field(u64, cpu_span_ns)
        __field(u64, clock_error_ns)
        __field(u64, projected_raw_ns)
        __field(u32, clock_state)
        __field(u32, cal_reason)
        __field(u32, drm_pipe)
        __field(u32, drm_frame_ns)
        __field(u32, drm_line_ns)
        __field(u32, drm_counter_mask)
        __field(u32, drm_counter_hook)
        __field(u32, drm_inmodeset)
        __field(u64, drm_offered_ns)
        __field(u64, drm_before)
        __field(u64, drm_after)
        __field(u64, drm_stored_ns)
        __field(u64, drm_previous_ns)
        __field(u32, drm_first)
        __field(u32, probe)
        __field(u32, sample_index)
        __field(u32, value_a)
        __field(u32, value_b)
        __field(u32, value_c)
        __field(u32, state0)
        __field(u32, low0)
        __field(u32, high0)
        __field(u32, state1)
        __field(u32, low1)
        __field(u32, high1)
    ),
    TP_fast_assign(
        __entry->mono_ns = ktime_get_ns();
        __entry->sample_raw_ns = ktime_get_raw_ns();
        __entry->trigger_line = obs->trigger_line;
        __entry->blank_start = obs->blank_start;
        __entry->blank_end = obs->blank_end;
        __entry->htotal = obs->htotal;
        __entry->vtotal = obs->vtotal;
        __entry->pixel_hz = obs->pixel_hz;
        __entry->to_active_ns = obs->to_active_ns;
        __entry->cal_gpu_ns = obs->cal_gpu_ns;
        __entry->cal_cpu_raw_ns = obs->cal_cpu_raw_ns;
        __entry->cal_before_ns = obs->cal_before_ns;
        __entry->cal_after_ns = obs->cal_after_ns;
        __entry->gpu_span_ns = obs->gpu_span_ns;
        __entry->cpu_span_ns = obs->cpu_span_ns;
        __entry->clock_error_ns = obs->clock_error_ns;
        __entry->projected_raw_ns = obs->projected_raw_ns;
        __entry->clock_state = obs->clock_state;
        __entry->cal_reason = obs->cal_reason;
        __entry->drm_pipe = obs->drm_pipe;
        __entry->drm_frame_ns = obs->drm_frame_ns;
        __entry->drm_line_ns = obs->drm_line_ns;
        __entry->drm_counter_mask = obs->drm_counter_mask;
        __entry->drm_counter_hook = obs->drm_counter_hook;
        __entry->drm_inmodeset = obs->drm_inmodeset;
        __entry->drm_offered_ns = obs->drm_offered_ns;
        __entry->drm_before = obs->drm_before;
        __entry->drm_after = obs->drm_after;
        __entry->drm_stored_ns = obs->drm_stored_ns;
        __entry->drm_previous_ns = obs->drm_previous_ns;
        __entry->drm_first = obs->drm_first;
        __entry->probe = obs->probe;
        __entry->sample_index = obs->sample_index;
        __entry->value_a = obs->value_a;
        __entry->value_b = obs->value_b;
        __entry->value_c = obs->value_c;
        __entry->phase = obs->phase;
        __entry->gpu = obs->gpu;
        __entry->head = obs->head;
        __entry->layer = obs->layer;
        __entry->crtc = obs->crtc;
        __entry->plane = obs->plane;
        __entry->fb = obs->fb;
        __entry->slot = obs->slot;
        __entry->result = obs->result;
        __entry->fence_context = obs->fence_context;
        __entry->fence_seqno = obs->fence_seqno;
        __entry->apply_id = obs->apply_id;
        __entry->layer_timer = obs->layer_timer;
        __entry->raster_timer = obs->raster_timer;
        __entry->raster_periods = obs->raster_periods;
        __entry->active_raw_ns = obs->active_raw_ns;
        __entry->state0 = words[0];
        __entry->low0 = words[1];
        __entry->high0 = words[2];
        __entry->state1 = words[3];
        __entry->low1 = words[4];
        __entry->high1 = words[5];
    ),
    TP_printk("phase=%u gpu=%u head=%u layer=%u slot=%u fb=%u result=%d "
              "mono=%llu raw=%llu timer=%llu frame=%u before=%llu after=%llu "
              "prev=%llu offered=%llu stored=%llu first=%u hz=%llu ht=%u vt=%u "
              "a=%u b=%u c=%u lo=%u hi=%u lo2=%u hi2=%u periods=%u",
              __entry->phase, __entry->gpu, __entry->head, __entry->layer,
              __entry->slot, __entry->fb, __entry->result,
              __entry->mono_ns, __entry->sample_raw_ns, __entry->raster_timer,
              __entry->drm_frame_ns, __entry->drm_before, __entry->drm_after,
              __entry->drm_previous_ns, __entry->drm_offered_ns,
              __entry->drm_stored_ns, __entry->drm_first, __entry->pixel_hz,
              __entry->htotal, __entry->vtotal, __entry->value_a, __entry->value_b,
              __entry->value_c, __entry->low0, __entry->high0, __entry->low1, __entry->high1,
              __entry->raster_periods)
);
#endif

#undef TRACE_INCLUDE_PATH
#define TRACE_INCLUDE_PATH .
#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_FILE nucleus-trace
#include <trace/define_trace.h>
