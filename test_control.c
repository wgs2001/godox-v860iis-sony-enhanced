#include "control.h"
#include <assert.h>
#include <stdio.h>

#define send(e,n) handle(&f, ON_CAMERA_HOME, e, n)
int main(void) {
    struct flash f = boot(NULL);
    assert(f.mode == TTL && f.fec == 0);
    for (int c = OTHER; c <= BUSY; ++c) {
        if (c == ON_CAMERA_HOME) continue;
        assert(handle(&f, c, DIAL, 1) == PASS_THROUGH);
        assert(handle(&f, c, TOGGLE, 0) == PASS_THROUGH);
        assert(f.mode == TTL && f.fec == 0);
    }
    assert(send(DIAL, 2) == HANDLED && f.fec == 20);
    send(TOGGLE, 0);
    send(DIAL, 3);
    assert(f.mode == MANUAL && f.power == -180 && f.fec == 20);
    send(DIAL, INT16_MAX);
    assert(f.power == 0);
    send(DIAL, INT16_MIN);
    assert(f.power == -210);
    f.extended = true;
    send(DIAL, -3);
    assert(f.power == -240);
    uint8_t r[4];
    save_fec(&f, r);
    f = boot(r);
    assert(f.mode == TTL && f.fec == 20 && !f.extended);
    for (int v = -90; v <= 90; ++v) {
        f.fec = v;
        save_fec(&f, r);
        assert(boot(r).fec == v);
        for (int bit = 0; bit < 32; ++bit) {
            r[bit/8] ^= 1u << (bit%8);
            assert(boot(r).fec == 0);
            r[bit/8] ^= 1u << (bit%8);
        }
    }
    send(DIAL, INT16_MIN);
    assert(f.fec == -90);
    f.fine = true;
    send(DIAL, 10);
    assert(f.fec == -60);
    calibrate(&f, -15);
    assert(effective_fec(&f) == -45 && f.fec == -60);
    send(DIAL, INT16_MAX);
    assert(f.fec == 90 && effective_fec(&f) == 90);
    ttl_result(&f, true, -211);
    assert(send(TCM, 0) == NO_SAMPLE);
    ttl_result(&f, true, -90);
    send(SLEEP, 0);
    assert(send(DIAL, -1) == WOKE && f.fec == 90);
    assert(send(TCM, 0) == NO_SAMPLE);
    ttl_result(&f, true, -90);
    send(DIAL, -1);
    assert(send(TCM, 0) == NO_SAMPLE);
    ttl_result(&f, true, -120);
    assert(send(TCM, 0) == HANDLED && f.mode == MANUAL && f.power == -120);
    send(DIAL, 1);
    assert(f.power == -117);
    send(SLEEP, 0);
    assert(send(WAKE, 0) == WOKE && f.mode == MANUAL);
    puts("PASS: controls, bounds, 181 FEC records, 5792 bit flips, wake, calibration, TCM");
}
