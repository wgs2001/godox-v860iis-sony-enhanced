#include "sony.h"
#include <assert.h>

static unsigned calls;
static bool commit(void *ptr, enum event event, const struct sony_values *out) {
    struct sony_snapshot *s = ptr;
    ++calls;
    assert(event != LONG_MODE);
    s->mode_flags = out->mode_flags;
    s->fec = out->fec;
    s->power = out->power;
    return true;
}

static bool reject(void *ptr, enum event event, const struct sony_values *out) {
    (void)ptr;
    (void)event;
    (void)out;
    return false;
}

static unsigned writes;
static bool store(void *ptr, const uint8_t record[4]) {
    ++writes;
    if (!ptr) return false;
    for (int i = 0; i < 4; ++i) ((uint8_t *)ptr)[i] = record[i];
    return true;
}

static void session_test(void) {
    struct sony_session p = {0};
    struct sony_snapshot s = {.confirmed=true, .on_shoe=true, .home=true,
                              .mode_flags=0x91, .power=42};
    uint8_t record[4] = {0};
    assert(sony_start(&p,&s,record,commit,&s) == PASS_THROUGH);
    s.lock = 1;
    assert(sony_event(&p,&s,DIAL,1,0,commit,&s) == BLOCKED);
    s.lock = 0;
    s.ready = true;
    assert(sony_start(&p,&s,record,reject,&s) == REJECTED && !p.started);
    assert(sony_start(&p,&s,record,commit,&s) == HANDLED);
    assert(s.mode_flags == 0x90 && !s.fec && s.power == 42);
    assert(sony_event(&p,&s,DIAL,1,0,reject,&s) == REJECTED && !p.dirty);
#define EVENT(k,n,t) sony_event(&p,&s,k,n,t,commit,&s)
#define PRESS(k,i,t) sony_press(&p,&s,k,i,t,commit,&s)
    assert(EVENT(DIAL,-1,UINT32_MAX-200) == HANDLED && p.dirty);
    assert(EVENT(DIAL,-1,UINT32_MAX-100) == HANDLED);
    assert(!sony_flush(&p,&s,898,store,record) && !writes);
    s.ready = false;
    assert(!sony_flush(&p,&s,899,store,record) && !writes);
    s.ready = true;
    assert(!sony_flush(&p,&s,900,store,0) && writes == 1 && p.dirty);
    assert(!sony_flush(&p,&s,901,store,record) && writes == 1);
    assert(sony_flush(&p,&s,1900,store,record) && writes == 2);
    assert(!sony_flush(&p,&s,3000,store,record) && writes == 2);
    assert(boot(record).fec == -20);
    assert(PRESS(MODE_LONG,UINT32_MAX,3010) == PASS_THROUGH);
    assert(PRESS(MODE_SHORT,UINT32_MAX,3020) == BLOCKED && s.mode_flags == 0x90);
    assert(PRESS(MODE_SHORT,0,3030) == HANDLED && s.mode_flags == 0x91);
    assert(sony_start(&p,&s,record,commit,&s) == PASS_THROUGH);
    s.asleep = true;
    assert(EVENT(DIAL,1,3040) == WOKE && s.power == 42 && s.mode_flags == 0x91);
    s.asleep = false;
    assert(PRESS(MODE_SHORT,1,3050) == HANDLED);
    assert(PRESS(SET_SHORT,2,3100) == HANDLED);
    assert(PRESS(SET_SHORT,2,3200) == BLOCKED);
    assert(PRESS(SET_LONG,3,3300) == PASS_THROUGH && !p.input.timer.pending);
    assert(PRESS(SET_SHORT,4,3400) == HANDLED);
    s.menu = 1;
    assert(EVENT(POLL,0,3450) == HANDLED && !p.input.timer.pending);
    s.menu = 0;
    assert(PRESS(SET_SHORT,5,3500) == HANDLED && s.fec == (uint8_t)-4);
    assert(PRESS(SET_SHORT,6,3600) == HANDLED && !s.fec && p.dirty);
    assert(PRESS(SET_SHORT,7,3700) == HANDLED);
    assert(PRESS(SET_SHORT,8,3800) == HANDLED && !p.dirty);
    assert(EVENT(DIAL,1,3900) == HANDLED && p.dirty);
    s.fec = 0;
    assert(!sony_flush(&p,&s,4900,store,record) && !p.dirty && writes == 2);
    struct sony_session reboot = {0};
    assert(sony_start(&reboot,&s,record,commit,&s) == HANDLED && s.fec == (uint8_t)-4);
    uint8_t req = s.fec;
    assert(!sony_correct(&s,false,1,&req));
    assert(!sony_correct(&s,true,1,&s.fec));
    assert(!sony_correct(&s,true,10,&req));
    s.wireless = 1;
    assert(!sony_correct(&s,true,1,&req));
    s.wireless = 0;
    s.mode_flags = 1;
    assert(!sony_correct(&s,true,1,&req));
    s.mode_flags = 0;
    assert(sony_correct(&s,true,1,&req) && req == (uint8_t)-2);
    assert(!sony_correct(&s,true,1,&req) && s.fec == (uint8_t)-4);
}

static void native_boot_test(void) {
    unsigned before = writes;
    for (int code = 0; code < 256; ++code) {
        struct sony_session p = {0};
        struct sony_snapshot s = {.confirmed=true, .on_shoe=true, .home=true,
            .ready=true, .mode_flags=0x91, .power=22, .fec=code};
        enum result result = sony_start_v17(&p,&s,commit,&s);
        if (code % 2 || (code > 18 && code < 238)) {
            assert(result == PASS_THROUGH && !p.started && s.mode_flags == 0x91);
            continue;
        }
        assert(result == HANDLED && s.mode_flags == 0x90 && s.power == 22);
        assert(s.fec == code && p.native_storage);
        assert(sony_event(&p,&s,DIAL,code == 18 ? -1 : 1,0,commit,&s) == HANDLED);
        assert(s.fec != code && !p.dirty);
        assert(!sony_flush(&p,&s,2000,store,0) && writes == before);
    }
}

int main(void) {
    assert(sony_snapshot_valid(0) == false);
    assert(sony_route(0, 0, WITH_SET, DIAL, 1, 0, commit, 0) == PASS_THROUGH);
    assert(sony_event(0, 0, POLL, 0, 0, commit, 0) == PASS_THROUGH);
    assert(sony_press(0, 0, MODE_SHORT, 0, 0, commit, 0) == PASS_THROUGH);
    assert(sony_start_v17(0, 0, commit, 0) == PASS_THROUGH);
    assert(!sony_flush(0, 0, 0, 0, 0));
    struct sony_session reset = {.started = true, .dirty = true, .last_press = 9};
    sony_session_reset(&reset);
    assert(!reset.started && !reset.dirty && reset.last_press == 0);
    struct sony_snapshot invalid = {.mode_flags = 2, .fec = 0, .power = 0};
    assert(!sony_snapshot_valid(&invalid));
    invalid.mode_flags = 0;
    invalid.power = 43;
    assert(!sony_snapshot_valid(&invalid));
    invalid.power = 42;
    invalid.lock = 2;
    assert(!sony_snapshot_valid(&invalid));
    invalid.lock = 0;
    assert(sony_snapshot_valid(&invalid));
    native_boot_test();
    session_test();
    struct input_state state = {0};
    struct sony_snapshot s = {.confirmed=true, .on_shoe=true, .ready=true, .home=true};
#define SEND(key,n,t) sony_route(&state,&s,WITH_SET,key,n,t,commit,&s)
    for (int level = -9; level <= 9; ++level) {
        for (int bias = -9; bias <= 9; ++bias) {
            uint8_t request;
            int target = level + bias;
            if (target > 9) target = 9;
            if (target < -9) target = -9;
            assert(ttl_request((uint8_t)(2*level),bias,&request));
            assert(request == (uint8_t)(2*target));
        }
        for (int delta = -1; delta <= 1; delta += 2) {
            s.fec = (uint8_t)(2*level);
            assert(SEND(DIAL,delta,0) == HANDLED);
            int next = level + delta;
            assert(s.fec == (uint8_t)(2*(next < -9 || next > 9 ? level : next)));
        }
    }
    uint8_t request = 7;
    assert(!ttl_request(1,0,&request) && !ttl_request(0,10,&request) && request==7);
    s.mode_flags = 0x90;
    assert(SEND(TOGGLE,0,1) == HANDLED && s.mode_flags == 0x91);
    for (int code = 0; code < 256; ++code) {
        for (int delta = -1; delta <= 1; delta += 2) {
            s.power = code;
            enum result result = SEND(DIAL,delta,2);
            if (code > 42 || code % 2) {
                assert(result == PASS_THROUGH && s.power == code);
            } else {
                int next = code - 2*delta;
                assert(result == HANDLED && s.power == (next < 0 || next > 42 ? code : next));
            }
        }
    }
    s.power = 42;
    assert(SEND(TOGGLE,0,3) == HANDLED && s.mode_flags == 0x90);
    s.fec = (uint8_t)-6;
    SEND(SINGLE_SET,0,10);
    SEND(SINGLE_SET,0,120);
    assert(s.fec == 0);
    SEND(SINGLE_SET,0,200);
    SEND(SINGLE_SET,0,320);
    assert(s.fec == (uint8_t)-6);
    calls = 0;
    s.lock = 1;
    s.menu = 1;
    assert(SEND(DIAL,1,400) == BLOCKED);
    s.lock = 0;
    assert(SEND(DIAL,1,500) == PASS_THROUGH);
    s.menu = 0;
    s.wireless = 2;
    assert(SEND(DIAL,1,600) == PASS_THROUGH);
    s.wireless = 0;
    s.confirmed = false;
    assert(SEND(TOGGLE,0,700) == PASS_THROUGH && calls == 0);
    return 0;
}
