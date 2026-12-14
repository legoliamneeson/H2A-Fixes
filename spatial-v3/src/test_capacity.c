// Standalone queue checks plus a silent device test. Build without linking the proxy.
#include "spatial_atmos.c"
#include <assert.h>
#include <stdio.h>

int main(void) {
    static float samples[1920];
    _Static_assert(ATMOS_POSITIONAL_VOICES == 128 && ATMOS_MAX_VOICES == 136, "capacity");
    g_active = 1;
    g_max_dyn = ATMOS_MAX_DYN;
    for (int i = 0; i < ATMOS_MAX_VOICES; ++i) {
        samples[0] = (i + 1) / 136.f;
        atmos_push_obj(i, samples, 1920, 1, 0, 1, 0, 1);
        g_objs[i].rendered_ms = GetTickCount();
    }
    for (int i = 0; i < ATMOS_MAX_VOICES; ++i) {
        assert(g_objs[i].ring[0] == (i + 1) / 136.f);
        assert(atmos_obj_pending(i));
        assert(atmos_overhead_live(i) == (i < 128));
        atmos_reset_obj(i);
        assert(!atmos_overhead_live(i));
    }
    assert(!atmos_obj_pending(136));
    g_active = 0;
    puts("PASS 128 independent positions and 8 protected center queues");
    samples[0] = 0;
    if (!atmos_start(48000, NULL)) {
        atmos_stop();
        puts("No spatial endpoint available");
        return 2;
    }
    int objects = atmos_max_dyn();
    for (int i = 0; i < ATMOS_MAX_VOICES; ++i)
        atmos_push_obj(i, samples, 1920, 1, 0, 1, 0, 1);
    Sleep(300);
    atmos_stop();
    int drained = 0;
    for (int i = 0; i < ATMOS_MAX_VOICES; ++i)
        drained += g_objs[i].rd > 0;
    printf("Endpoint limit %d, queues consumed %d/136\n", objects, drained);
    return drained == ATMOS_MAX_VOICES ? 0 : 3;
}
