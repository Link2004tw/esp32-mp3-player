#pragma once

#include <stdint.h>

enum class AudioCmd : uint8_t {
    PlayTrack,
    Next,
    Prev,
    VolUp,
    VolDown,
    Stop,
    BtSuspend,
    BtResume,
};

struct AudioCommand {
    AudioCmd cmd;
};

struct TrackEndEvent {
    char track[64];
    char artist[64];
    char playlist[32];
    uint32_t duration_played;
    uint32_t track_duration;
    bool skipped;
};

enum class UiSignal : uint8_t {
    WifiToggle,
};
