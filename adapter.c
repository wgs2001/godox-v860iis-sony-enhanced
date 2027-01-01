#include "adapter.h"

static bool supported(const struct flash *live) {
    if (live->fec < -90 || live->fec > 90 || live->fec % 10) return false;
    if (live->mode == TTL) return true;
    return live->mode == MANUAL && live->power >= -210 &&
           live->power <= 0 && live->power % 10 == 0;
}

enum result route_input(struct input_state *state, const struct native_view *view,
                        enum stage stage, enum event key, int16_t ticks,
                        uint32_t ms, apply_fn apply, void *device) {
    const struct flash *live = &view->live;
    bool enabled = stage >= DIAL_ONLY && stage <= WITH_SET;
    bool local = enabled && view->on_shoe && view->standalone && !view->wireless;
    bool ready = local && view->home && view->stock_ready && !view->editing &&
                 !view->busy && !view->locked && supported(live);
    if (!ready || live->asleep || live->mode != TTL || stage != WITH_SET)
        state->timer.pending = false;
    if (!local || stage != WITH_SET || live->fec != state->last_fec)
        state->restore_fec = 0;

    if (key == DOUBLE_SET) return REJECTED;
    if (local && view->locked && key == DIAL) return BLOCKED;
    if (!ready) return key == POLL ? HANDLED : PASS_THROUGH;

    // TOGGLE is emitted only after the native short/long decision.
    if (key == TOGGLE && (stage == DIAL_ONLY || live->asleep ||
        live->power < -210 || live->power > 0 || live->power % 10)) {
        state->timer.pending = false;
        return PASS_THROUGH;
    }
    if (key == SINGLE_SET && stage != WITH_SET) return PASS_THROUGH;
    return dispatch(state, live, ON_CAMERA_HOME, key, ticks, ms, apply, device);
}
