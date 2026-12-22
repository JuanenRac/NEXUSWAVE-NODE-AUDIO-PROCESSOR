// NEXUSWAVE-NODE-AUDIO-PROCESSOR - detects that a source has gone silent.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#pragma once

#include <cstdint>

namespace nexuswave {

// Silence is declared when the level stays under the threshold for the whole hold time (a zero hold time
// declares it on the first quiet step). A level that is not a number counts as quiet.
class SilenceDetector {
public:
    SilenceDetector(float threshold, std::uint32_t hold_ms) : threshold_(threshold), hold_ms_(hold_ms) {}

    bool update(float level, std::uint32_t elapsed_ms) {
        // A level that is not a number counts as quiet; a loud level is never silent, whatever the hold time.
        const bool quiet = !(level >= threshold_);
        quiet_ms_ = quiet ? quiet_ms_ + elapsed_ms : 0;
        return quiet && quiet_ms_ >= hold_ms_;
    }

private:
    float threshold_;
    std::uint32_t hold_ms_;
    std::uint64_t quiet_ms_ = 0;
};

}  // namespace nexuswave
