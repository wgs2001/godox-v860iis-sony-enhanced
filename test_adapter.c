#include "adapter.h"
#include <assert.h>

static unsigned calls;
static bool commit(void *target, enum event cause, const struct flash *next) {
    ++calls;
    if (cause != SINGLE_SET) *(struct flash *)target = *next;
    return true;
}

int main(void) {
    struct input_state state = {0};
    struct native_view v = {0};
#define ROUTE(stage,key,t) route_input(&state,&v,stage,key,1,t,commit,&v.live)
    for (unsigned mask = 0; mask < 256; ++mask) {
        v = (struct native_view){boot(0), mask&1, mask&2, mask&4, mask&8,
                                mask&16, mask&32, mask&64, mask&128};
        calls = 0;
        enum result result = ROUTE(DIAL_ONLY,DIAL,0);
        if ((mask & 51) == 19) assert(result == BLOCKED);
        else if (mask == 15) assert(result == HANDLED);
        else assert(result == PASS_THROUGH);
        assert(calls == (mask == 15));
        assert(v.live.fec == (mask == 15 ? 10 : 0));
    }
    v = (struct native_view){.live=boot(0), .on_shoe=true, .standalone=true,
                             .home=true, .stock_ready=true};
    assert(ROUTE(STOCK_ONLY,DIAL,0) == PASS_THROUGH);
    assert(ROUTE(DIAL_ONLY,TOGGLE,0) == PASS_THROUGH);
    assert(ROUTE(DIAL_MODE,SINGLE_SET,0) == PASS_THROUGH);
    assert(ROUTE(DIAL_MODE,LONG_MODE,0) == PASS_THROUGH);
    assert(ROUTE(DIAL_MODE,TOGGLE,0) == HANDLED && v.live.mode == MANUAL);
    assert(ROUTE(WITH_SET,SINGLE_SET,1) == PASS_THROUGH);
    v.live.power = 1;
    assert(ROUTE(DIAL_ONLY,DIAL,2) == PASS_THROUGH);
    v.live.power = -210;
    v.live.asleep = true;
    v.locked = true;
    assert(ROUTE(DIAL_ONLY,DIAL,3) == BLOCKED && v.live.asleep);
    v.locked = false;
    assert(ROUTE(DIAL_ONLY,DIAL,4) == WOKE && v.live.power == -210);
    assert(ROUTE(DIAL_ONLY,DIAL,5) == HANDLED && v.live.power == -200);
    assert(ROUTE(DIAL_MODE,TOGGLE,6) == HANDLED);
    assert(ROUTE(WITH_SET,DIAL,7) == HANDLED);
    ROUTE(WITH_SET,SINGLE_SET,10);
    v.busy = true;
    ROUTE(WITH_SET,POLL,50);
    v.busy = false;
    ROUTE(WITH_SET,SINGLE_SET,110);
    assert(v.live.fec == 10);
    ROUTE(WITH_SET,SINGLE_SET,200);
    assert(v.live.fec == 0);
    v.on_shoe = false;
    ROUTE(WITH_SET,POLL,250);
    v.on_shoe = true;
    ROUTE(WITH_SET,SINGLE_SET,300);
    ROUTE(WITH_SET,SINGLE_SET,400);
    assert(v.live.fec == 0);
    return 0;
}
