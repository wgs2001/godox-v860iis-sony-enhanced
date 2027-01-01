#include "input.h"

enum result dispatch(struct input_state *s, const struct flash *live,
                     enum context ctx, enum event key, int16_t ticks,
                     uint32_t ms, apply_fn apply, void *device) {
    // Only completed short MODE actions arrive as TOGGLE. Long MODE stays native.
    if (live->fec != s->last_fec) {
        s->restore_fec = 0;
        s->timer.pending = false;
        s->last_fec = live->fec;
    }
    enum set_input input = key == SINGLE_SET ? SET_CLICK :
                           key == POLL ? SET_POLL : SET_CANCEL;
    enum set_action action = set_gesture(&s->timer, live, ctx, input, ms);
    if (input != SET_CANCEL) {
        if (action == SET_IDLE) return HANDLED;
        if (action != SET_DOUBLE) {
            // A poll cannot be forwarded as a physical key. Deliver the
            // deferred click explicitly. Subsequent polls recheck context.
            if (key == SINGLE_SET && !s->timer.pending) return PASS_THROUGH;
            if (apply && apply(device, SINGLE_SET, live)) return HANDLED;
            s->timer.pending = false;
            return REJECTED;
        }
        key = DOUBLE_SET;
    } else if (key == DOUBLE_SET) {
        return REJECTED; // synthesized internally only
    }
    struct flash next = *live;
    next.previous_fec = s->restore_fec;
    enum result result = handle(&next, ctx, key, ticks);
    if (result == PASS_THROUGH || result == BLOCKED) return result;
    if (!apply || !apply(device, result == WOKE ? WAKE : key, &next))
        return REJECTED;
    s->restore_fec = next.previous_fec;
    s->last_fec = next.fec;
    return result;
}
