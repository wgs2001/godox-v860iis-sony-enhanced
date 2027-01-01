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

int main(void) {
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
