#ifndef V860_INPUT_H
#define V860_INPUT_H
#include "control.h"

struct input_state {
    struct set_timer timer;
    int restore_fec;
    int last_fec;
};
// The caller supplies a fresh native snapshot on every event and poll.
// apply must accept the entire change synchronously or reject it unchanged.
// Forward PASS_THROUGH exactly once. Never replay BLOCKED or REJECTED.
typedef bool (*apply_fn)(void *device, enum event cause, const struct flash *next);
enum result dispatch(struct input_state *state, const struct flash *live,
                     enum context ctx, enum event key, int16_t ticks,
                     uint32_t ms, apply_fn apply, void *device);
#endif
