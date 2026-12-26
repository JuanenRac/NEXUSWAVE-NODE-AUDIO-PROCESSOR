// NEXUSWAVE-NODE-AUDIO-PROCESSOR - what this node says to the server and to its panel while the chip takes no audio.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// No input or output is read or written on the chip. The readings exist only as a simulation, off at every start and
// switched on from the serial port (`sim normal`): made-up levels go into the source selector of the node. They are marked
// as simulated wherever they go.

#pragma once

#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/node_link.hpp"
#include "source_selector.hpp"

namespace nexuswave {

enum class ProcessorScenario { kOff, kNormal, kPrimarySilent, kBothSilent, kDropout };

// The scenario "dropout": the primary source is there for the first part of each period and silent for the rest.
constexpr std::uint64_t kDropoutPeriodMs = 15000;
constexpr std::uint64_t kDropoutSilentFromMs = 10000;

class ProcessorLinkApp : public NodeWithout {
public:
    // milliseconds: a counter of milliseconds (the steady clock when empty).
    explicit ProcessorLinkApp(std::function<std::uint64_t()> milliseconds = {})
        : NodeWithout("audio_processor_not_on_chip"), milliseconds_(std::move(milliseconds)) {}

    std::vector<std::string> health_messages() override {
        std::vector<std::string> out = NodeWithout::health_messages();
        const std::lock_guard<std::mutex> lock(mutex_);
        if (scenario_ != ProcessorScenario::kOff) out.push_back("simulated_readings");
        return out;
    }

    std::vector<std::string> sim_modes() override { return {"off", "normal", "backup", "silence", "dropout"}; }

    std::string sim_mode() override {
        const std::lock_guard<std::mutex> lock(mutex_);
        return sim_modes()[static_cast<std::size_t>(scenario_)];
    }

    bool set_sim(const std::string& mode) override {
        const std::vector<std::string> modes = sim_modes();
        for (std::size_t i = 0; i < modes.size(); ++i) {
            if (mode != modes[i]) continue;
            const std::lock_guard<std::mutex> lock(mutex_);
            scenario_ = static_cast<ProcessorScenario>(i);
            selector_.emplace(SelectorConfig{});
            last_ms_ = now();
            started_ms_ = last_ms_;
            switched_ms_ = last_ms_;
            switches_seen_ = 0;
            return true;
        }
        return false;
    }

    // "sim", "sim off|normal|backup|silence|dropout" and "source" (the readings, one per line) on the serial port.
    bool command(const std::string& line, std::string& answer) {
        if (line == "source") {
            const std::optional<Values> values = step();
            if (!values) {
                answer = "no readings: the chip takes no audio yet; sim normal shows made-up ones";
                return true;
            }
            answer = std::string("SIMULATED\nactive_source=") + (values->backup_active ? "backup" : "primary") +
                     "\nlevel_primary_dbfs=" + text(values->primary_dbfs) + "\nlevel_backup_dbfs=" + text(values->backup_dbfs) +
                     "\nswitches=" + std::to_string(values->switches) +
                     "\nactive_for_s=" + std::to_string(values->active_for_s) + "\n";
            return true;
        }
        if (line != "sim" && line.rfind("sim ", 0) != 0) return false;
        const std::string word = line.size() > 4 ? line.substr(4) : std::string();
        if (set_sim(word)) {
            answer = word == "off" ? "simulated readings off" : "SIMULATED readings on: nothing is measured";
        } else {
            answer = "sim off | normal | backup | silence | dropout (made-up levels, not kept after a restart)";
        }
        return true;
    }

    bool panel_view(PanelView& out) override {
        const std::optional<Values> values = step();
        if (!values) return false;
        out.simulated = true;
        out.readings = {
            {"active_source", values->backup_active ? "backup" : "primary", values->backup_active ? "warn" : "ok"},
            {"level_primary_dbfs", text(values->primary_dbfs), values->primary_silent ? "alarm" : "ok"},
            {"level_backup_dbfs", text(values->backup_dbfs), values->backup_silent ? "alarm" : "ok"},
            {"switches", std::to_string(values->switches), ""}};
        return true;
    }

    bool readings(NodeReadings& out) override {
        const std::optional<Values> values = step();
        if (!values) return false;
        out = NodeReadings{"audio.source.status",
                           {{"level_primary_dbfs", values->primary_dbfs},
                            {"level_backup_dbfs", values->backup_dbfs},
                            {"active_backup", values->backup_active ? 1.0 : 0.0},
                            {"switches", static_cast<double>(values->switches)},
                            {"active_for_s", static_cast<double>(values->active_for_s)}},
                           true};
        return true;
    }

    std::vector<NodeAlarm> alarms() override {
        const std::optional<Values> values = step();
        const bool primary = values && values->primary_silent && !values->backup_silent;
        const bool both = values && values->primary_silent && values->backup_silent;
        return {{"sim_primary_silent", "warning", "Simulated: the primary source is silent", primary},
                {"sim_both_silent", "critical", "Simulated: both sources are silent", both}};
    }

private:
    struct Values {
        double primary_dbfs;
        double backup_dbfs;
        bool primary_silent;
        bool backup_silent;
        bool backup_active;
        std::uint32_t switches;
        std::uint64_t active_for_s;  // whole seconds since the source in use was chosen
    };

    std::uint64_t now() const {
        if (milliseconds_) return milliseconds_();
        return static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
    }

    // One step of the selector with the levels of the scenario; nothing while the simulation is off.
    std::optional<Values> step() {
        const std::lock_guard<std::mutex> lock(mutex_);
        if (scenario_ == ProcessorScenario::kOff) return std::nullopt;
        const std::uint64_t at = now();
        const bool present = scenario_ == ProcessorScenario::kNormal ||
                             (scenario_ == ProcessorScenario::kDropout && (at - started_ms_) % kDropoutPeriodMs < kDropoutSilentFromMs);
        const double primary = present ? -12.0 : -90.0;
        const double backup = scenario_ == ProcessorScenario::kBothSilent ? -90.0 : -14.0;
        selector_->update(linear(primary), linear(backup), static_cast<std::uint32_t>(at - last_ms_));
        last_ms_ = at;
        if (selector_->switches() != switches_seen_) {
            switches_seen_ = selector_->switches();
            switched_ms_ = at;
        }
        return Values{primary,
                      backup,
                      selector_->primary_silent(),
                      selector_->backup_silent(),
                      selector_->active() == Source::kBackup,
                      selector_->switches(),
                      (at - switched_ms_) / 1000U};
    }

    static float linear(double dbfs) { return static_cast<float>(std::pow(10.0, dbfs / 20.0)); }

    static std::string text(double value) {
        char out[32];
        std::snprintf(out, sizeof out, "%.1f", value);
        return out;
    }

    std::function<std::uint64_t()> milliseconds_;
    std::mutex mutex_;
    ProcessorScenario scenario_ = ProcessorScenario::kOff;
    std::optional<SourceSelector> selector_;
    std::uint64_t last_ms_ = 0;
    std::uint64_t started_ms_ = 0;
    std::uint64_t switched_ms_ = 0;
    std::uint32_t switches_seen_ = 0;
};

}  // namespace nexuswave
