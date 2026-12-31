#include "control.h"
#include <assert.h>
#include <stdio.h>

#define send(e,n) handle(&f, ON_CAMERA_HOME, e, n)
int main(void) {
    struct flash f = boot(NULL);
    assert(f.mode == TTL && f.fec == 0);
    for (int c = OTHER; c <= BUSY; ++c) {
        if (c == ON_CAMERA_HOME) continue;
        for (int e = DIAL; e <= LONG_MODE; ++e)
            assert(handle(&f, c, e, 1) == PASS_THROUGH);
        assert(f.mode == TTL && !f.fec && !f.asleep);
    }
    assert(send(SINGLE_SET,0) == PASS_THROUGH);
    assert(send(LONG_MODE,0) == PASS_THROUGH);
    assert(send(DOUBLE_SET,0) == HANDLED && !f.fec);
    send(DIAL,-2);
    send(DOUBLE_SET,0);
    assert(!f.fec);
    send(DOUBLE_SET,0);
    assert(f.fec == -20);
    send(DOUBLE_SET,0);
    send(DIAL,1);
    send(DIAL,-1);
    send(DOUBLE_SET,0);
    assert(!f.fec);
    send(DIAL,2);
    send(TOGGLE,0);
    assert(f.mode == MANUAL && send(DOUBLE_SET,0) == PASS_THROUGH);
    send(DIAL,INT16_MAX);
    assert(f.power == 0);
    send(DIAL,INT16_MIN);
    assert(f.power == -210);
    send(DIAL,3);
    send(SLEEP,0);
    assert(send(DIAL,1) == WOKE && f.power == -180);
    send(TOGGLE,0);
    assert(f.mode == TTL && f.fec == 20);
    send(TOGGLE,0);
    assert(f.power == -180);
    uint8_t r[4];
    save_fec(&f,r);
    f = boot(r);
    assert(f.mode == TTL && f.fec == 20);
    send(DIAL,INT16_MIN);
    assert(f.fec == -90);
    send(DIAL,INT16_MAX);
    assert(f.fec == 90);
    for (int v = -90; v <= 90; ++v) {
        f.fec = v;
        save_fec(&f,r);
        int restored = boot(r).fec;
        assert(restored % 10 == 0 && restored-v <= 5 && restored-v >= -5);
        for (int bit = 0; bit < 32; ++bit) {
            r[bit/8] ^= 1u << (bit%8);
            assert(boot(r).fec == 0);
            r[bit/8] ^= 1u << (bit%8);
        }
    }
    puts("PASS: minimal controls, context isolation, bounds, sleep, FEC migration");
}
