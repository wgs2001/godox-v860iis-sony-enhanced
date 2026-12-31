#ifndef V860_CONTROL_H
#define V860_CONTROL_H
#include <stdbool.h>
#include <stdint.h>

// Exposure unit is 1/30 EV. Manual power is relative to full output.
enum mode { TTL, MANUAL };
enum context { OTHER, ON_CAMERA_HOME, MENU, WIRELESS, LOCKED, BUSY };
enum event { DIAL, TOGGLE, SLEEP, WAKE, TCM };
enum result { PASS_THROUGH, HANDLED, WOKE, NO_SAMPLE };
struct flash {
    enum mode mode;
    int fec, power, bias, sample;
    bool asleep, fine, extended, sampled;
};
struct flash boot(const uint8_t record[4]);
void save_fec(const struct flash *f, uint8_t record[4]);
enum result handle(struct flash *f, enum context ctx, enum event e, int16_t ticks);
int effective_fec(const struct flash *f);
void calibrate(struct flash *f, int measured_error);
void ttl_result(struct flash *f, bool valid, int actual_output);
#endif
