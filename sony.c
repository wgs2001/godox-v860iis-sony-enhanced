#include "sony.h"

static int signed_fec(uint8_t code) {
    return code < 128 ? code : (int)code - 256;
}

static bool valid_fec(int value) {
    return value >= -18 && value <= 18 && value % 2 == 0;
}

bool sony_snapshot_valid(const struct sony_snapshot *s) {
    if (!s) return false;
    return (s->mode_flags & 3) <= 1 && valid_fec(signed_fec(s->fec)) &&
           s->power <= 42 && !(s->power & 1) && s->lock <= 1;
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

void sony_session_reset(struct sony_session *p) {
    if (p) *p = (struct sony_session){0};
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
    if (!state || !s) return PASS_THROUGH;
    int fec = signed_fec(s->fec);
    unsigned mode = s->mode_flags & 3;
    bool valid = s->confirmed && sony_snapshot_valid(s);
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

static bool eligible(const struct sony_snapshot *s) {
    return sony_snapshot_valid(s) && s->confirmed && s->on_shoe && s->ready && s->home && !s->asleep &&
           !s->wireless && !s->menu && !s->edit && !s->lock &&
           (s->mode_flags & 3) <= 1 && valid_fec(signed_fec(s->fec)) &&
           s->power <= 42 && !(s->power & 1);
}

static enum result start(struct sony_session *p, const struct sony_snapshot *s,
                         uint8_t fec, bool native, sony_commit commit, void *ctx) {
    if (!p || p->started || !eligible(s)) return PASS_THROUGH;
    struct sony_values out = {s->mode_flags & 0xfc, fec, s->power};
    if (!commit || !commit(ctx, COLD_BOOT, &out)) return REJECTED;
    p->started = true;
    p->saved = out.fec;
    p->native_storage = native;
    p->input.last_fec = signed_fec(fec) * 5;
    return HANDLED;
}

enum result sony_start_v17(struct sony_session *p, const struct sony_snapshot *s,
                           sony_commit commit, void *ctx) {
    if (!p || !s) return PASS_THROUGH;
    return start(p, s, s->fec, true, commit, ctx);
}

enum result sony_start(struct sony_session *p, const struct sony_snapshot *s,
                       const uint8_t record[4], sony_commit commit, void *ctx) {
    struct flash initial = boot(record);
    return start(p, s, (uint8_t)(initial.fec / 5), false, commit, ctx);
}

enum result sony_event(struct sony_session *p, const struct sony_snapshot *s,
                       enum event key, int16_t ticks, uint32_t ms,
                       sony_commit commit, void *ctx) {
    if (!p || !s) return PASS_THROUGH;
    if (!p->started) {
        if (key == DIAL && s->confirmed && s->on_shoe && !s->wireless && s->lock == 1)
            return BLOCKED;
        return key == POLL ? HANDLED : PASS_THROUGH;
    }
    uint8_t before = s->fec;
    bool ttl = eligible(s) && !(s->mode_flags & 3);
    enum result r = sony_route(&p->input, s, WITH_SET, key, ticks, ms, commit, ctx);
    if (!p->native_storage && ttl && r == HANDLED && (key == DIAL || key == SINGLE_SET)) {
        uint8_t value = (uint8_t)(p->input.last_fec / 5);
        if (value != before) {
            p->pending = value;
            p->changed_ms = ms;
            p->dirty = value != p->saved;
        }
    }
    return r;
}

enum result sony_press(struct sony_session *p, const struct sony_snapshot *s,
                       enum sony_decision d, uint32_t id, uint32_t ms,
                       sony_commit commit, void *ctx) {
    if (!p || !s) return PASS_THROUGH;
    uint32_t diff = id - p->last_press;
    if (p->seen_press && (!diff || diff > UINT32_MAX / 2)) return BLOCKED;
    p->seen_press = true;
    p->last_press = id;
    enum event key = d == MODE_SHORT ? TOGGLE : d == MODE_LONG ? LONG_MODE :
                     d == SET_SHORT ? SINGLE_SET : OTHER_KEY;
    return sony_event(p, s, key, 0, ms, commit, ctx);
}

bool sony_flush(struct sony_session *p, const struct sony_snapshot *s,
                uint32_t ms, sony_store store, void *ctx) {
    if (!p || !s || !p->started || p->native_storage || !p->dirty || !eligible(s) || !store ||
        ms - p->changed_ms < 1000) return false;
    if (s->fec != p->pending) {
        p->dirty = false;
        return false;
    }
    struct flash f = {.fec = signed_fec(p->pending) * 5};
    uint8_t record[4];
    save_fec(&f, record);
    p->changed_ms = ms;
    if (!store(ctx, record)) return false;
    p->saved = p->pending;
    p->dirty = false;
    return true;
}

bool sony_correct(const struct sony_snapshot *s, bool calibrated, int8_t thirds,
                  uint8_t *request) {
    if (!calibrated || !eligible(s) || (s->mode_flags & 3) ||
        !request || *request != s->fec || request == &s->fec) return false;
    return ttl_request(s->fec, thirds, request);
}
