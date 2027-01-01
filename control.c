#include "control.h"

static int clamp(int x, int lo, int hi) {
    return x < lo ? lo : x > hi ? hi : x;
}

struct flash boot(const uint8_t r[4]) {
    struct flash f = {.mode = TTL, .power = -210};
    if (r && r[0] == 0x46 && r[1] == 1 && r[2] <= 180 &&
        r[2] + r[3] == 255) {
        // Round legacy fine-step records to the nearest third of a stop.
        f.fec = (((int)r[2] + 5) / 10 - 9) * 10;
    }
    return f;
}

// Caller owns storage and should coalesce writes after the dial settles.
void save_fec(const struct flash *f, uint8_t r[4]) {
    r[0] = 0x46;
    r[1] = 1;
    r[2] = (uint8_t)(90 + clamp(f->fec, -90, 90));
    r[3] = (uint8_t)(255 - r[2]);
}

// The hardware adapter must distinguish confirmed gestures from raw key presses.
enum result handle(struct flash *f, enum context ctx, enum event e, int16_t ticks) {
    // The adapter must give the native lock priority over menu/busy state.
    // BLOCKED consumes the event without waking or forwarding any ticks.
    if (ctx == LOCKED && e == DIAL) return BLOCKED;
    if (ctx != ON_CAMERA_HOME) return PASS_THROUGH;
    if (e == SLEEP) {
        f->asleep = true;
        return HANDLED;
    }
    if (e == WAKE) {
        if (!f->asleep) return PASS_THROUGH;
        f->asleep = false;
        return WOKE;
    }
    if (e != DIAL && e != TOGGLE && e != DOUBLE_SET) return PASS_THROUGH;
    if ((e == DIAL && ticks == 0) || (e == DOUBLE_SET && f->mode != TTL))
        return PASS_THROUGH;
    if (f->asleep) {
        f->asleep = false;
        return WOKE;
    }
    if (e == TOGGLE) {
        f->mode = f->mode == TTL ? MANUAL : TTL;
    } else if (e == DOUBLE_SET) {
        if (f->fec) {
            f->previous_fec = f->fec;
            f->fec = 0;
        } else {
            f->fec = f->previous_fec;
        }
    } else {
        int delta = clamp(ticks, -21, 21) * 10;
        if (f->mode == TTL) {
            f->fec = clamp(f->fec + delta, -90, 90);
            f->previous_fec = 0;
        } else {
            f->power = clamp(f->power + delta, -210, 0);
        }
    }
    return HANDLED;
}

// Timing defaults for the simulator. Unsigned subtraction handles clock wrap.
enum set_action set_gesture(struct set_timer *t, const struct flash *f,
                            enum context ctx, enum set_input input, uint32_t now) {
    const uint32_t debounce_ms = 35, window_ms = 300;
    if (input == SET_CANCEL || ctx != ON_CAMERA_HOME || f->mode != TTL || f->asleep) {
        t->pending = false;
        return input == SET_CLICK ? SET_FORWARD : SET_IDLE;
    }
    bool expired = t->pending && now - t->first_ms >= window_ms;
    if (input == SET_POLL) {
        if (!expired) return SET_IDLE;
        t->pending = false;
        return SET_FORWARD;
    }
    if (!t->pending || expired) {
        t->pending = true;
        t->first_ms = now;
        return expired ? SET_FORWARD_AND_WAIT : SET_IDLE;
    }
    if (now - t->first_ms < debounce_ms) return SET_IDLE;
    t->pending = false;
    return SET_DOUBLE;
}
