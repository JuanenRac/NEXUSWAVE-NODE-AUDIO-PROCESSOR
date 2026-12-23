// NEXUSWAVE-NODE-AUDIO-PROCESSOR - chooses between a primary and a backup audio source.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Host simulation only: the levels are given by the caller, nothing here reads a real input.

#pragma once

#include <cstdint>

#include "silence_detector.hpp"

namespace nexuswave {

enum class Source { kPrimary, kBackup };

struct SelectorConfig {
    float threshold = 0.01F;           // level under which a source counts as quiet
    std::uint32_t hold_ms = 300;       // quiet time before a source is declared silent
    std::uint32_t return_ms = 1000;    // healthy time of the primary before going back to it
    std::uint32_t min_dwell_ms = 500;  // minimum time on a source before the next switch
    bool auto_return = true;           // go back to the primary when it has recovered
};

// Starts on the primary. It moves to the backup when the primary is silent and the backup is not, and goes
// back when the primary has been healthy for `return_ms` (or when the backup falls silent while the primary
// is not). Two silent sources change nothing. A minimum dwell time stops the selector from flapping; the
// first switch is not held back by it.
class SourceSelector {
public:
    explicit SourceSelector(const SelectorConfig& config)
        : config_(config),
          primary_(config.threshold, config.hold_ms),
          backup_(config.threshold, config.hold_ms),
          dwell_ms_(config.min_dwell_ms) {}

    // One step with the level of each source and the time elapsed since the previous step.
    Source update(float primary_level, float backup_level, std::uint32_t elapsed_ms) {
        primary_silent_ = primary_.update(primary_level, elapsed_ms);
        backup_silent_ = backup_.update(backup_level, elapsed_ms);
        primary_healthy_ms_ = primary_level >= config_.threshold ? add(primary_healthy_ms_, elapsed_ms) : 0;
        dwell_ms_ = add(dwell_ms_, elapsed_ms);
        if (dwell_ms_ < config_.min_dwell_ms) {
            return active_;
        }
        if (active_ == Source::kPrimary) {
            if (primary_silent_ && !backup_silent_) {
                switch_to(Source::kBackup);
            }
        } else if (backup_silent_ && !primary_silent_) {
            switch_to(Source::kPrimary);
        } else if (config_.auto_return && primary_level >= config_.threshold && primary_healthy_ms_ >= config_.return_ms) {
            switch_to(Source::kPrimary);
        }
        return active_;
    }

    Source active() const { return active_; }
    bool primary_silent() const { return primary_silent_; }
    bool backup_silent() const { return backup_silent_; }
    bool both_silent() const { return primary_silent_ && backup_silent_; }
    std::uint32_t switches() const { return switches_; }

private:
    // Stays at the largest count: a node runs for more than the 49 days that 32 bits of milliseconds hold.
    static std::uint32_t add(std::uint32_t total, std::uint32_t elapsed_ms) {
        return elapsed_ms > UINT32_MAX - total ? UINT32_MAX : total + elapsed_ms;
    }

    void switch_to(Source source) {
        active_ = source;
        dwell_ms_ = 0;
        ++switches_;
    }

    SelectorConfig config_;
    SilenceDetector primary_;
    SilenceDetector backup_;
    Source active_ = Source::kPrimary;
    bool primary_silent_ = false;
    bool backup_silent_ = false;
    std::uint32_t primary_healthy_ms_ = 0;
    std::uint32_t dwell_ms_;
    std::uint32_t switches_ = 0;
};

}  // namespace nexuswave
