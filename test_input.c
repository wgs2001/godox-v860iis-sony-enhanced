#include "input.h"
#include <assert.h>
static int singles;
static bool accept = true;
static bool apply(void *device, enum event cause, const struct flash *next) {
    if (!accept) return false;
    if (cause == SINGLE_SET) ++singles;
    else *(struct flash *)device = *next;
    return true;
}
int main(void) {
    struct flash f = boot(0);
    struct input_state s = {0};
#define SEND(c,k,t) dispatch(&s,&f,c,k,1,t,apply,&f)
#define HOME(k,t) SEND(ON_CAMERA_HOME,k,t)
    assert(HOME(DIAL,0)==HANDLED && f.fec==10);
    HOME(SINGLE_SET,10);
    HOME(SINGLE_SET,110);
    assert(f.fec==0);
    accept=false;
    HOME(SINGLE_SET,200);
    assert(HOME(SINGLE_SET,300)==REJECTED && !f.fec);
    accept=true;
    HOME(SINGLE_SET,400);
    HOME(SINGLE_SET,500);
    assert(f.fec==10);
    HOME(SINGLE_SET,600);
    HOME(SINGLE_SET,900);
    assert(singles==1);
    HOME(POLL,1200);
    HOME(POLL,1300);
    assert(singles==2);
    HOME(SINGLE_SET,1400);
    assert(HOME(KEY_ZM,1450)==PASS_THROUGH);
    assert(SEND(MENU,DIAL,1500)==PASS_THROUGH);
    HOME(POLL,1800);
    assert(singles==2);
    assert(HOME(KEY_TEST,1900)==PASS_THROUGH);
    assert(HOME(KEY_SYNC,2000)==PASS_THROUGH);
    assert(HOME(LONG_MODE,2100)==PASS_THROUGH);
    HOME(SLEEP,2200);
    assert(SEND(LOCKED,DIAL,2300)==BLOCKED && f.asleep);
    assert(HOME(DIAL,2400)==WOKE && f.fec==10);
    HOME(TOGGLE,2500);
    assert(HOME(SINGLE_SET,2600)==PASS_THROUGH);
    HOME(DIAL,2700);
    assert(f.mode==MANUAL && f.power==-200);
    return 0;
}
