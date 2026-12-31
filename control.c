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
