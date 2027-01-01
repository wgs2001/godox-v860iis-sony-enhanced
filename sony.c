#include "sony.h"

static int signed_fec(uint8_t code) {
    return code < 128 ? code : (int)code - 256;
}

static bool valid_fec(int value) {
    return value >= -18 && value <= 18 && value % 2 == 0;
}

bool ttl_request(uint8_t display_fec, int8_t correction_thirds, uint8_t *request) {
    int value = signed_fec(display_fec);
    if (!request || !valid_fec(value) || correction_thirds < -9 || correction_thirds > 9)
        return false;
    value += 2 * correction_thirds;
    if (value > 18) value = 18;
    if (value < -18) value = -18;
    *request = (uint8_t)value;
    return true;
}

struct transaction {
    uint8_t flags;
    sony_commit commit;
    void *device;
};

static bool encode(void *opaque, enum event cause, const struct flash *next) {
    struct transaction *tx = opaque;
    struct sony_values values = {
        .mode_flags = (tx->flags & 0xfc) | (next->mode == MANUAL ? 1 : 0),
        .fec = (uint8_t)(next->fec / 5),
        .power = (uint8_t)(-next->power / 5)
    };
    return tx->commit && tx->commit(tx->device, cause, &values);
}

enum result sony_route(struct input_state *state, const struct sony_snapshot *s,
                       enum stage stage, enum event key, int16_t ticks, uint32_t ms,
                       sony_commit commit, void *device) {
    int fec = signed_fec(s->fec);
    unsigned mode = s->mode_flags & 3;
    bool valid = s->confirmed && mode <= 1 && valid_fec(fec) &&
                 s->power <= 42 && s->power % 2 == 0;
    struct native_view view = {
        .live = {.mode = mode == 1 ? MANUAL : TTL, .asleep = s->asleep,
                 .fec = fec * 5, .power = -5 * s->power},
        .on_shoe = s->confirmed && s->on_shoe,
        .standalone = s->wireless == 0, .wireless = s->wireless != 0,
        .home = s->home, .editing = s->menu != 0 || s->edit != 0,
        .stock_ready = valid && s->ready && s->lock == 0,
        .busy = !s->ready, .locked = s->lock == 1
    };
    struct transaction tx = {s->mode_flags, commit, device};
    return route_input(state, &view, stage, key, ticks, ms, encode, &tx);
}
