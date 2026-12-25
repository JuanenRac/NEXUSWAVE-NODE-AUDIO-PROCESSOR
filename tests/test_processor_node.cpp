// NEXUSWAVE-NODE-AUDIO-PROCESSOR - host tests of the source choice, the processing and the profiles together.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <string>
#include <vector>

#include "processor_node.hpp"

using nexuswave::ProcessorNode;
using nexuswave::Source;
using nexuswave::dsp::StereoFrame;

static int failures = 0;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

namespace {

struct MemoryProfiles : nexuswave::ProfileStore {
    std::map<std::string, std::string> items;
    bool fail_writes = false;
    bool read(const std::string& key, std::string& out) override {
        const auto found = items.find(key);
        if (found == items.end()) {
            return false;
        }
        out = found->second;
        return true;
    }
    bool write(const std::string& key, const std::string& text) override {
        if (fail_writes) {
            return false;
        }
        items[key] = text;
        return true;
    }
};

constexpr std::uint32_t kRate = 48000;
constexpr std::size_t kBlock = 480;  // 10 ms

std::vector<StereoFrame> block(float level) {
    std::vector<StereoFrame> frames(kBlock);
    for (std::size_t i = 0; i < frames.size(); ++i) {
        const float value = i % 48 < 24 ? level : -level;
        frames[i] = StereoFrame{value, value};
    }
    return frames;
}

void test_source_change_and_ceiling() {
    MemoryProfiles store;
    ProcessorNode node(store, kRate);
    CHECK(node.ready());
    CHECK(node.start());
    CHECK(node.profile().name == "safe");
    const auto programme = block(0.5F);
    const auto backup = block(0.25F);
    const auto silent = block(0.0F);
    std::vector<StereoFrame> out(kBlock);
    for (int i = 0; i < 100; ++i) {
        node.process(programme.data(), backup.data(), out.data(), kBlock);
    }
    CHECK(node.selector().active() == Source::kPrimary);
    CHECK(out.back().left == 0.5F);
    for (int i = 0; i < 40; ++i) {
        node.process(silent.data(), backup.data(), out.data(), kBlock);
    }
    CHECK(node.selector().active() == Source::kBackup);
    CHECK(out.back().left == 0.25F);
    // A primary that is gone altogether, and a backup far over full scale: nothing passes the ceiling.
    const auto loud = block(6.0F);
    const float ceiling = static_cast<float>(std::pow(10.0, -1.0 / 20.0));
    bool under = true;
    for (int i = 0; i < 100; ++i) {
        node.process(nullptr, loud.data(), out.data(), kBlock);
        for (const StereoFrame& frame : out) {
            under = under && std::fabs(frame.left) <= ceiling && std::fabs(frame.right) <= ceiling;
        }
    }
    CHECK(under);
    const std::string status = node.command("status");
    CHECK(status.find("\"profile\":\"safe\",\"source\":\"backup\"") != std::string::npos);
    CHECK(status.find("\"meters\":{\"frames\":") != std::string::npos);
}

void test_bad_input() {
    MemoryProfiles store;
    ProcessorNode node(store, kRate);
    std::vector<StereoFrame> bad(kBlock, StereoFrame{std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity()});
    const auto backup = block(0.25F);
    std::vector<StereoFrame> out(kBlock);
    bool finite = true;
    for (int i = 0; i < 60; ++i) {
        node.process(bad.data(), backup.data(), out.data(), kBlock);
        for (const StereoFrame& frame : out) {
            finite = finite && std::isfinite(frame.left) && std::isfinite(frame.right);
        }
    }
    CHECK(finite);
    CHECK(node.selector().active() == Source::kBackup);  // a source of rubbish counts as silent
    node.process(nullptr, nullptr, out.data(), kBlock);
    node.process(bad.data(), backup.data(), out.data(), 0);
    ProcessorNode wrong(store, 8000);
    CHECK(!wrong.ready());
    wrong.process(backup.data(), nullptr, out.data(), kBlock);
    CHECK(out.front().left == 0.0F && out.back().right == 0.0F);
}

void test_profiles() {
    MemoryProfiles store;
    {
        ProcessorNode node(store, kRate);
        CHECK(node.command("profile load speech") == "in use: speech");
        CHECK(node.command("profile save studio-a") == "saved: studio-a");
        CHECK(node.command("profile save safe").rfind("not saved", 0) == 0);
        CHECK(node.command("profile save ../x").rfind("not saved", 0) == 0);
        CHECK(node.command("profile load active.name").rfind("not loaded", 0) == 0);
        CHECK(node.command("profile load nothing").rfind("not loaded", 0) == 0);
        CHECK(node.profile().name == "studio-a");
    }
    {
        ProcessorNode node(store, kRate);  // after a restart
        CHECK(node.start());
        CHECK(node.profile().name == "studio-a");
        CHECK(node.profile().settings.multiband_enabled);
        CHECK(node.command("profile show").rfind("NXPROC 1\nname = studio-a\n", 0) == 0);
    }
    store.items["studio-a"] = store.items["studio-a"].substr(0, 40);  // damaged
    {
        ProcessorNode node(store, kRate);
        CHECK(!node.start());
        CHECK(node.profile().name == "safe");
        CHECK(!node.profile().settings.multiband_enabled);
    }
    ProcessorNode node(store, kRate);
    std::string error;
    CHECK(node.import("NXPROC 1\nname = night\noutput_gain_db = -3\nend\n", error));
    CHECK(node.profile().name == "safe");  // stored, not in use
    CHECK(node.load("night", error));
    CHECK(node.profile().settings.output_gain_db == -3.0F);
    CHECK(!node.import("NXPROC 1\nname = night\nceiling_db = 4\nend\n", error));
    CHECK(!node.import("NXPROC 1\nname = music\nend\n", error));
    store.fail_writes = true;
    CHECK(!node.save("other", error));
    CHECK(node.profile().name == "night");
    CHECK(node.command("help").find("profile load") != std::string::npos);
    CHECK(node.command("reboot").rfind("unknown command", 0) == 0);
    CHECK(node.command(std::string(200, 'a')) == "too long");
}

void test_a_profile_that_cannot_be_remembered() {
    MemoryProfiles store;
    ProcessorNode node(store, kRate);
    store.fail_writes = true;
    CHECK(node.command("profile load speech") == "speech: in use, but it could not be remembered");
    CHECK(node.profile().name == "speech");
    CHECK(node.command("profile load nothing") == "not loaded: no such profile");
    CHECK(node.profile().name == "speech");
    std::string error;
    CHECK(!node.import("NXPROC 1\nname = night\nend\n", error) && error == "could not be saved");
    ProcessorNode again(store, kRate);  // nothing was remembered
    CHECK(again.start());
    CHECK(again.profile().name == "safe");
}

void test_start_with_a_store_that_cannot_be_written() {
    MemoryProfiles store;
    store.items["active.name"] = "speech";
    store.fail_writes = true;
    ProcessorNode node(store, kRate);
    CHECK(node.start());  // the stored profile was used
    CHECK(node.profile().name == "speech");
}

void test_blocks_shorter_than_a_millisecond() {
    MemoryProfiles store;
    ProcessorNode node(store, kRate);
    const StereoFrame silent{};
    const StereoFrame backup{0.25F, 0.25F};
    StereoFrame out{};
    // One frame at a time: the parts of a millisecond add up, so 300 ms of silence are 14400 blocks.
    for (int i = 0; i < 14399; ++i) {
        node.process(&silent, &backup, &out, 1);
    }
    CHECK(node.selector().active() == Source::kPrimary);
    node.process(&silent, &backup, &out, 1);
    CHECK(node.selector().active() == Source::kBackup);
    CHECK(node.selector().switches() == 1);
    for (int i = 0; i < 48 * 600; ++i) {
        node.process(&silent, &silent, &out, 1);
    }
    CHECK(node.selector().both_silent() && node.selector().active() == Source::kBackup);
    CHECK(node.command("status").find("\"both_silent\":true,\"switches\":1") != std::string::npos);
}

}  // namespace

int main() {
    test_a_profile_that_cannot_be_remembered();
    test_start_with_a_store_that_cannot_be_written();
    test_blocks_shorter_than_a_millisecond();
    test_source_change_and_ceiling();
    test_bad_input();
    test_profiles();
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
