/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdatomic.h>
#include <stdbool.h>

/* Exercise the connector handoff without kernel locks or a display. */
typedef atomic_int atomic_t;
#define atomic_set(s, v) atomic_store(s, v)
#define atomic_read(s) atomic_load(s)
#define atomic_fetch_andnot(mask, s) atomic_fetch_and(s, ~(mask))
enum NvKmsContentProtection { OFF, HDCP1, TYPE0, TYPE1, FAILED };
#include "../kernel-open/nvidia-drm/nvidia-drm-cp.h"

int main(void)
{
    atomic_t state = 0;
    enum NvKmsContentProtection seen;
    assert(nv_drm_cp_level(&state) == OFF);
    assert(!nv_drm_cp_take(&state, &seen));

    for (enum NvKmsContentProtection first = OFF; first <= FAILED; first++) {
        for (enum NvKmsContentProtection last = OFF; last <= FAILED; last++) {
            /* Publication before the worker takes the pending state. */
            nv_drm_cp_publish(&state, first);
            nv_drm_cp_publish(&state, last);
            assert(nv_drm_cp_level(&state) == last);
            assert(nv_drm_cp_take(&state, &seen) && seen == last);
            assert(!nv_drm_cp_take(&state, &seen));
            assert(nv_drm_cp_level(&state) == last);

            /* Publication while the worker applies its previous snapshot. */
            nv_drm_cp_publish(&state, first);
            assert(nv_drm_cp_take(&state, &seen));
            nv_drm_cp_publish(&state, last);
            assert(seen == first);
            assert(nv_drm_cp_take(&state, &seen) && seen == last);
            assert(!nv_drm_cp_take(&state, &seen));
        }
    }
    return 0;
}
