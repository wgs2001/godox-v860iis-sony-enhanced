#include "control.h"

static int clamp(int x, int lo, int hi) {
    return x < lo ? lo : x > hi ? hi : x;
}

struct flash boot(const uint8_t r[4]) {
    struct flash f = {.mode = TTL, .power = -210};
    if (r && r[0] == 0x46 && r[1] == 1 && r[2] <= 180 &&
        r[2] + r[3] == 255)
        f.fec = (int)r[2] - 90;
    return f;
}

// Caller owns storage and should coalesce writes after the dial settles.
void save_fec(const struct flash *f, uint8_t r[4]) {
    r[0] = 0x46;
    r[1] = 1;
    r[2] = (uint8_t)(90 + clamp(f->fec, -90, 90));
    r[3] = (uint8_t)(255 - r[2]);
}

int effective_fec(const struct flash *f) {
    return clamp(f->fec + f->bias, -90, 90);
}

void calibrate(struct flash *f, int measured_error) {
    f->bias = -clamp(measured_error, -30, 30);
    f->sampled = false;
}

static int floor_power(const struct flash *f) {
    return f->extended ? -240 : -210;
}

// Only a confirmed main-flash output can be used, never a preflash or FEC.
void ttl_result(struct flash *f, bool valid, int output) {
    f->sampled = valid && !f->asleep && f->mode == TTL &&
                 output >= floor_power(f) && output <= 0;
    if (f->sampled) f->sample = output;
}

enum result handle(struct flash *f, enum context ctx, enum event e, int16_t ticks) {
    if (e == WAKE && f->asleep) {
        f->asleep = false;
        return WOKE;
    }
    if (ctx != ON_CAMERA_HOME) return PASS_THROUGH;
    if (e == SLEEP) {
        f->sampled = false;
        f->asleep = true;
        return HANDLED;
    }
    if (e == WAKE || (e == DIAL && !ticks)) return PASS_THROUGH;
    if (f->asleep) {
        f->asleep = false;
        return WOKE;
    }
    switch (e) {
    case DIAL: {
        long delta = (long)ticks * (f->fine ? 3 : 10);
        delta = delta > 240 ? 240 : delta < -240 ? -240 : delta;
        if (f->mode == TTL)
            f->fec = clamp(f->fec + (int)delta, -90, 90);
        else
            f->power = clamp(f->power + (int)delta, floor_power(f), 0);
        break;
    }
    case TOGGLE:
        f->mode = f->mode == TTL ? MANUAL : TTL;
        break;
    case TCM:
        if (f->mode != TTL || !f->sampled || f->sample < floor_power(f))
            return NO_SAMPLE;
        f->mode = MANUAL;
        f->power = f->sample;
        break;
    default:
        return PASS_THROUGH;
    }
    f->sampled = false;
    return HANDLED;
}
