#ifndef V860_SONY_H
#define V860_SONY_H
#include "adapter.h"

// Candidate byte fields from V1.7 only. The caller must independently verify
// attachment, readiness, home screen and the validity of the entire snapshot.
struct sony_snapshot {
    bool confirmed, on_shoe, ready, home, asleep;
    uint8_t mode_flags, wireless, menu, edit, lock, fec, power;
};

// Values for a native transaction, not RAM writes. Use cause to select fields.
// Keep display/record compensation separate from the calibrated TTL request.
struct sony_values {
    uint8_t mode_flags, fec, power;
};
typedef bool (*sony_commit)(void *, enum event, const struct sony_values *);
enum result sony_route(struct input_state *, const struct sony_snapshot *,
                       enum stage, enum event, int16_t ticks, uint32_t ms,
                       sony_commit, void *device);
bool ttl_request(uint8_t display_fec, int8_t correction_thirds, uint8_t *request);
#endif
