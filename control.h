#ifndef V860_CONTROL_H
#define V860_CONTROL_H
#include <stdbool.h>
#include <stdint.h>

// Exposure unit is 1/30 EV. Manual power is relative to full output.
enum mode { TTL, MANUAL };
enum context { OTHER, ON_CAMERA_HOME, MENU, WIRELESS, LOCKED, BUSY };
enum event { DIAL, TOGGLE, SLEEP, WAKE, DOUBLE_SET, SINGLE_SET, LONG_MODE, KEY_SYNC, KEY_ZM, KEY_TEST, POLL, OTHER_KEY, COLD_BOOT };
enum result { PASS_THROUGH, HANDLED, WOKE, BLOCKED, REJECTED };
struct flash {
    enum mode mode;
    int fec, power, previous_fec;
    bool asleep;
};
struct flash boot(const uint8_t record[4]);
void save_fec(const struct flash *f, uint8_t record[4]);
enum result handle(struct flash *f, enum context ctx, enum event e, int16_t ticks);
// Feed completed short SET clicks and periodic polls. Reset on any other
// gesture, mode, power or screen change. Each instance starts zeroed.
enum set_input { SET_CLICK, SET_POLL, SET_CANCEL };
enum set_action { SET_IDLE, SET_FORWARD, SET_DOUBLE, SET_FORWARD_AND_WAIT };
struct set_timer {
    uint32_t first_ms;
    bool pending;
};
enum set_action set_gesture(struct set_timer *timer, const struct flash *f,
                            enum context ctx, enum set_input input, uint32_t now_ms);
#endif
