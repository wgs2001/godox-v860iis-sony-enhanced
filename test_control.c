#include "control.h"
#include <assert.h>
#include <stdio.h>

#define send(e,n) handle(&f, ON_CAMERA_HOME, e, n)
static void test_clicks(void) {
    struct flash f = boot(NULL);
    struct set_timer t = {0};
    for (unsigned gap = 0; gap <= 600; gap++) {
        uint32_t start = UINT32_MAX - 120;
        assert(set_gesture(&t,&f,ON_CAMERA_HOME,SET_CLICK,start) == SET_IDLE);
        enum set_action a = set_gesture(&t,&f,ON_CAMERA_HOME,SET_CLICK,start+gap);
        assert(a == (gap < 35 ? SET_IDLE : gap < 300 ? SET_DOUBLE : SET_FORWARD_AND_WAIT));
        assert(set_gesture(&t,&f,ON_CAMERA_HOME,SET_POLL,start+gap+300) ==
               (a == SET_DOUBLE ? SET_IDLE : SET_FORWARD));
        assert(!t.pending);
    }
    for (int c = OTHER; c <= BUSY; c++) {
        if (c == ON_CAMERA_HOME) continue;
        set_gesture(&t,&f,ON_CAMERA_HOME,SET_CLICK,1);
        assert(set_gesture(&t,&f,c,SET_CLICK,99) == SET_FORWARD && !t.pending);
    }
    set_gesture(&t,&f,ON_CAMERA_HOME,SET_CLICK,1);
    assert(set_gesture(&t,&f,ON_CAMERA_HOME,SET_CANCEL,2) == SET_IDLE && !t.pending);
    send(TOGGLE,0);
    assert(set_gesture(&t,&f,ON_CAMERA_HOME,SET_CLICK,3) == SET_FORWARD);
    send(TOGGLE,0);
    send(SLEEP,0);
    assert(set_gesture(&t,&f,ON_CAMERA_HOME,SET_CLICK,4) == SET_FORWARD);
}

static void test_lock(void) {
    struct flash f = boot(NULL);
    send(DIAL,-2);
    for (int m = TTL; m <= MANUAL; ++m) {
        assert(send(KEY_SYNC,0) == PASS_THROUGH);
        assert(send(KEY_ZM,0) == PASS_THROUGH);
        assert(handle(&f,MENU,DIAL,6) == PASS_THROUGH);
        assert(send(LONG_MODE,0) == PASS_THROUGH);
        for (int i = INT16_MIN; ; ++i) {
            assert(handle(&f,LOCKED,DIAL,(int16_t)i) == BLOCKED);
            if (i == INT16_MAX) break;
        }
        assert(f.mode == (enum mode)m && f.fec == -20 && f.power == -210);
        send(SLEEP,0);
        assert(handle(&f,LOCKED,DIAL,6) == BLOCKED && f.asleep);
        assert(handle(&f,LOCKED,LONG_MODE,0) == PASS_THROUGH);
        assert(send(WAKE,0) == WOKE);
        send(TOGGLE,0);
    }
    send(DIAL,1);
    assert(f.fec == -10 && f.power == -210);
}

int main(void) {
    test_lock();
    test_clicks();
    struct flash f = boot(NULL);
    assert(f.mode == TTL && f.fec == 0);
    for (int c = OTHER; c <= BUSY; ++c) {
        if (c == ON_CAMERA_HOME) continue;
        for (int e = DIAL; e <= KEY_ZM; ++e)
            assert(handle(&f, c, e, 1) ==
                   (c == LOCKED && e == DIAL ? BLOCKED : PASS_THROUGH));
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
