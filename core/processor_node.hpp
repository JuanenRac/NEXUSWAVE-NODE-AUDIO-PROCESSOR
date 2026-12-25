// NEXUSWAVE-NODE-AUDIO-PROCESSOR - the function of the node: choose a source, process it, keep named profiles, report.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
//
// Host simulation only: the audio is given by the caller. No input or output of a board is read or written, and nothing here
// switches on any transmitter.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "audio_processor.hpp"
#include "processor_profile.hpp"
#include "source_selector.hpp"

namespace nexuswave {

// Where the node keeps its profiles: texts by name. The chip or the program gives the real one.
class ProfileStore {
public:
    virtual ~ProfileStore() = default;
    virtual bool read(const std::string& key, std::string& out) = 0;  // false when there is nothing under the key
    virtual bool write(const std::string& key, const std::string& text) = 0;
};

// The key that holds the name of the profile in use. It has a dot, so no profile can be called like it.
constexpr const char* kActiveProfileKey = "active.name";

// The one refusal of load() that leaves the asked profile in use.
constexpr const char* kNotRemembered = "in use, but it could not be remembered";

class ProcessorNode {
public:
    ProcessorNode(ProfileStore& store, std::uint32_t sample_rate, const SelectorConfig& selector = SelectorConfig{})
        : store_(store), rate_(sample_rate), selector_(selector) {
        dsp::built_in_profile("safe", profile_);
        ready_ = processor_.configure(profile_.settings, rate_);
    }

    // false when the sample rate is not supported; the node then puts out silence.
    bool ready() const { return ready_; }

    // Loads the profile that was in use. With none, or when it is refused, the node stays on the safe one; false means that
    // something was stored and could not be used.
    bool start() {
        std::string name;
        if (!store_.read(kActiveProfileKey, name)) {
            return true;
        }
        std::string error;
        // A profile that is in use counts as used, even when its name could not be written again.
        return load(name, error) || error == kNotRemembered;
    }

    // Puts a profile in use and remembers it. A refused one changes nothing.
    bool load(const std::string& name, std::string& error) {
        dsp::ProcessorProfile profile;
        if (!find(name, profile, error)) {
            return false;
        }
        if (!processor_.configure(profile.settings, rate_)) {
            error = "not accepted by the processor";
            return false;
        }
        profile_ = profile;
        if (!store_.write(kActiveProfileKey, name)) {
            error = kNotRemembered;
            return false;
        }
        return true;
    }

    // Keeps the settings in use under a name of its own. The names of the built-in profiles cannot be written over.
    bool save(const std::string& name, std::string& error) {
        dsp::ProcessorProfile profile = profile_;
        profile.name = name;
        dsp::ProcessorProfile built_in;
        std::string text;
        if (dsp::built_in_profile(name, built_in)) {
            error = "a built-in profile cannot be changed";
        } else if (!dsp::profile_to_text(profile, text)) {
            error = "name not allowed";
        } else if (!store_.write(name, text) || !store_.write(kActiveProfileKey, name)) {
            error = "could not be saved";
        } else {
            profile_ = profile;
            return true;
        }
        return false;
    }

    // Stores a profile received as text (it is not put in use). It is checked first.
    bool import(const std::string& text, std::string& error) {
        dsp::ProcessorProfile profile;
        dsp::ProcessorProfile built_in;
        if (!dsp::profile_from_text(text, profile, &error)) {
            return false;
        }
        if (dsp::built_in_profile(profile.name, built_in)) {
            error = "a built-in profile cannot be changed";
            return false;
        }
        if (!store_.write(profile.name, text)) {
            error = "could not be saved";
            return false;
        }
        return true;
    }

    // One block of each source; a null pointer is a source that delivers nothing. The chosen one goes through the processor
    // to out, which must hold count frames.
    void process(const dsp::StereoFrame* primary, const dsp::StereoFrame* backup, dsp::StereoFrame* out, std::size_t count) {
        if (!ready_) {
            for (std::size_t i = 0; i < count; ++i) {
                out[i] = dsp::StereoFrame{};
            }
            return;
        }
        // Whole milliseconds of the block; the rest is carried to the next one.
        remainder_ += static_cast<std::uint64_t>(count) * 1000U;
        const std::uint32_t elapsed_ms = static_cast<std::uint32_t>(remainder_ / rate_);
        remainder_ %= rate_;
        const Source source = selector_.update(level(primary, count), level(backup, count), elapsed_ms);
        const dsp::StereoFrame* chosen = source == Source::kPrimary ? primary : backup;
        for (std::size_t i = 0; i < count; ++i) {
            out[i] = processor_.process(chosen != nullptr ? chosen[i] : dsp::StereoFrame{});
        }
    }

    // State and meters as one JSON object. The meters start again after each call.
    std::string status_json() {
        return "{\"profile\":\"" + profile_.name + "\",\"source\":\"" +
               (selector_.active() == Source::kPrimary ? "primary" : "backup") +
               "\",\"both_silent\":" + (selector_.both_silent() ? "true" : "false") +
               ",\"switches\":" + std::to_string(selector_.switches()) +
               ",\"delay_frames\":" + std::to_string(processor_.delay()) +
               ",\"meters\":" + dsp::processor_meters_to_json(processor_.take_meters()) + "}";
    }

    // "status", "profile show", "profile load <name>", "profile save <name>" or "help".
    std::string command(const std::string& line) {
        constexpr const char* help = "status | profile show | profile load <name> | profile save <name> | help";
        if (line.size() > 80) {
            return "too long";
        }
        const std::string text = dsp::detail::trimmed(line);
        std::string error;
        if (text == "help") {
            return help;
        }
        if (text == "status") {
            return status_json();
        }
        if (text == "profile show") {
            std::string out;
            return dsp::profile_to_text(profile_, out) ? out : std::string("no profile");
        }
        if (text.rfind("profile load ", 0) == 0) {
            if (load(text.substr(13), error)) {
                return "in use: " + profile_.name;
            }
            return error == kNotRemembered ? profile_.name + ": " + error : "not loaded: " + error;
        }
        if (text.rfind("profile save ", 0) == 0) {
            return save(text.substr(13), error) ? "saved: " + profile_.name : "not saved: " + error;
        }
        return std::string("unknown command; ") + help;
    }

    const dsp::ProcessorProfile& profile() const { return profile_; }
    const SourceSelector& selector() const { return selector_; }
    dsp::AudioProcessor& processor() { return processor_; }

private:
    bool find(const std::string& name, dsp::ProcessorProfile& out, std::string& error) {
        if (dsp::built_in_profile(name, out)) {
            return true;
        }
        std::string text;
        dsp::ProcessorProfile profile;
        if (!dsp::profile_name_is_valid(name) || !store_.read(name, text)) {
            error = "no such profile";
            return false;
        }
        if (!dsp::profile_from_text(text, profile, &error)) {
            return false;
        }
        if (profile.name != name) {
            error = "it holds another name";
            return false;
        }
        out = profile;
        return true;
    }

    // Peak of both channels; samples that are not finite numbers do not count.
    static float level(const dsp::StereoFrame* frames, std::size_t count) {
        float peak = 0.0F;
        for (std::size_t i = 0; frames != nullptr && i < count; ++i) {
            const float a = std::fabs(frames[i].left);
            const float b = std::fabs(frames[i].right);
            peak = std::isfinite(a) && a > peak ? a : peak;
            peak = std::isfinite(b) && b > peak ? b : peak;
        }
        return peak;
    }

    ProfileStore& store_;
    std::uint32_t rate_;
    SourceSelector selector_;
    dsp::AudioProcessor processor_;
    dsp::ProcessorProfile profile_;
    std::uint64_t remainder_ = 0;
    bool ready_ = false;
};

}  // namespace nexuswave
