#ifndef V860_ADAPTER_H
#define V860_ADAPTER_H
#include "input.h"

// Fresh observations from the native event loop. Unknown facts default false.
// stock_ready includes a confirmed unlocked, idle and warning-free state.
struct native_view {
    struct flash live;
    bool on_shoe, standalone, home, stock_ready;
    bool locked, wireless, editing, busy;
};

enum stage { STOCK_ONLY, DIAL_ONLY, DIAL_MODE, WITH_SET };

enum result route_input(struct input_state *state, const struct native_view *view,
                        enum stage stage, enum event key, int16_t ticks,
                        uint32_t ms, apply_fn apply, void *device);
#endif
