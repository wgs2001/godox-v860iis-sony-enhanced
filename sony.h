#ifndef V860_SONY_H
#define V860_SONY_H
#include "adapter.h"

// Candidate byte fields from V1.7 only. The caller must independently verify
// attachment, readiness, home screen and the validity of the entire snapshot.
struct sony_snapshot {
    bool confirmed, on_shoe, ready, home, asleep;
    uint8_t mode_flags, wireless, menu, edit, lock, fec, power;
};
bool sony_snapshot_valid(const struct sony_snapshot *);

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

// One zeroed session per cold boot. IDs are monotonic per physical press.
// Long decisions and subsequent releases share an ID. Poll via sony_event.
struct sony_session {
    struct input_state input;
    uint32_t changed_ms, last_press;
    uint8_t saved, pending;
    bool started, dirty, seen_press, native_storage;
};
// Reset all per-boot state before starting a new V1.7 session.
void sony_session_reset(struct sony_session *);
enum sony_decision { MODE_SHORT, MODE_LONG, SET_SHORT, SET_LONG };
// Only after the original V1.7 loader has validated s->fec. The commit
// callback owns native save scheduling. Never use a second record here.
enum result sony_start_v17(struct sony_session *, const struct sony_snapshot *,
                           sony_commit, void *);
enum result sony_start(struct sony_session *, const struct sony_snapshot *,
                       const uint8_t record[4], sony_commit, void *);
enum result sony_event(struct sony_session *, const struct sony_snapshot *,
                       enum event, int16_t, uint32_t, sony_commit, void *);
enum result sony_press(struct sony_session *, const struct sony_snapshot *,
                       enum sony_decision, uint32_t id, uint32_t ms, sony_commit, void *);
typedef bool (*sony_store)(void *, const uint8_t record[4]);
bool sony_flush(struct sony_session *, const struct sony_snapshot *,
                uint32_t ms, sony_store, void *);
bool sony_correct(const struct sony_snapshot *, bool calibrated, int8_t thirds,
                  uint8_t *native_request);
#endif
