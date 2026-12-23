// NEXUSWAVE-NODE-AUDIO-PROCESSOR - tests of the source selector.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdint>
#include <cstdio>
#include <limits>

#include "../core/source_selector.hpp"

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

using nexuswave::SelectorConfig;
using nexuswave::Source;
using nexuswave::SourceSelector;

constexpr std::uint32_t kTick = 100;
constexpr float kLoud = 0.5F;
constexpr float kQuiet = 0.0F;

// Runs `ticks` steps of 100 ms with constant levels and returns the active source after the last one.
static Source run(SourceSelector& selector, float primary, float backup, int ticks) {
    Source active = selector.active();
    for (int i = 0; i < ticks; ++i) {
        active = selector.update(primary, backup, kTick);
    }
    return active;
}

static void test_healthy_primary_stays() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, kLoud, kLoud, 50) == Source::kPrimary);
    CHECK(selector.switches() == 0);
    CHECK(!selector.both_silent());
}

static void test_failover_after_the_hold_time() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, kQuiet, kLoud, 2) == Source::kPrimary);  // 200 ms quiet, hold is 300 ms
    CHECK(!selector.primary_silent());
    CHECK(run(selector, kQuiet, kLoud, 1) == Source::kBackup);
    CHECK(selector.primary_silent());
    CHECK(selector.switches() == 1);
}

static void test_return_needs_the_whole_recovery_time() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, kQuiet, kLoud, 3) == Source::kBackup);
    CHECK(run(selector, kLoud, kLoud, 9) == Source::kBackup);  // 900 ms healthy of 1000 ms
    CHECK(run(selector, kLoud, kLoud, 1) == Source::kPrimary);
    CHECK(selector.switches() == 2);
}

static void test_a_dip_restarts_the_recovery_time() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, kQuiet, kLoud, 3) == Source::kBackup);
    CHECK(run(selector, kLoud, kLoud, 5) == Source::kBackup);
    CHECK(run(selector, kQuiet, kLoud, 1) == Source::kBackup);  // one quiet step is not a silence, but resets
    CHECK(run(selector, kLoud, kLoud, 9) == Source::kBackup);
    CHECK(run(selector, kLoud, kLoud, 1) == Source::kPrimary);
}

static void test_both_silent_changes_nothing() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, kQuiet, kQuiet, 20) == Source::kPrimary);
    CHECK(selector.both_silent());
    CHECK(selector.switches() == 0);
}

static void test_flapping_primary_never_counts_as_silent() {
    SourceSelector selector{SelectorConfig{}};
    for (int i = 0; i < 40; ++i) {
        selector.update(i % 2 == 0 ? kLoud : kQuiet, kLoud, kTick);
    }
    CHECK(selector.active() == Source::kPrimary);
    CHECK(selector.switches() == 0);
}

static void test_without_auto_return_the_backup_stays() {
    SelectorConfig config;
    config.auto_return = false;
    SourceSelector selector{config};
    CHECK(run(selector, kQuiet, kLoud, 3) == Source::kBackup);
    CHECK(run(selector, kLoud, kLoud, 100) == Source::kBackup);
}

static void test_failing_backup_returns_to_the_primary_even_without_auto_return() {
    SelectorConfig config;
    config.auto_return = false;
    SourceSelector selector{config};
    CHECK(run(selector, kQuiet, kLoud, 3) == Source::kBackup);
    // The backup goes quiet while the primary is back. The minimum dwell time of 500 ms still has to pass.
    CHECK(run(selector, kLoud, kQuiet, 2) == Source::kBackup);  // 200 ms of the backup being quiet
    CHECK(run(selector, kLoud, kQuiet, 1) == Source::kBackup);  // silent now, but only 300 ms on the backup
    CHECK(run(selector, kLoud, kQuiet, 1) == Source::kBackup);  // 400 ms
    CHECK(run(selector, kLoud, kQuiet, 1) == Source::kPrimary);  // 500 ms
}

static void test_minimum_dwell_stops_a_quick_bounce() {
    SelectorConfig config;
    config.min_dwell_ms = 2000;
    SourceSelector selector{config};
    // The first switch is not held back.
    CHECK(run(selector, kQuiet, kLoud, 3) == Source::kBackup);
    // The primary is back and the backup dies, but the selector waits for the dwell time (2000 ms).
    CHECK(run(selector, kLoud, kQuiet, 16) == Source::kBackup);
    CHECK(run(selector, kLoud, kQuiet, 1) == Source::kBackup);  // 1700 ms
    CHECK(run(selector, kLoud, kQuiet, 3) == Source::kPrimary);  // 2000 ms at the third step
}

static void test_both_sources_dead_then_the_backup_comes_back() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, kQuiet, kQuiet, 10) == Source::kPrimary);
    CHECK(run(selector, kQuiet, kLoud, 1) == Source::kBackup);
    CHECK(!selector.both_silent());
}

static void test_level_at_the_threshold_is_healthy() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, 0.01F, kLoud, 50) == Source::kPrimary);
    CHECK(!selector.primary_silent());
    CHECK(selector.switches() == 0);
}

static void test_one_long_step_can_fail_over() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(selector.update(kQuiet, kLoud, 300) == Source::kBackup);
    CHECK(selector.switches() == 1);
}

static void test_zero_elapsed_time_changes_nothing() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, kQuiet, kLoud, 2) == Source::kPrimary);  // 200 ms quiet
    for (int i = 0; i < 100; ++i) {
        CHECK(selector.update(kQuiet, kLoud, 0) == Source::kPrimary);
    }
    CHECK(selector.switches() == 0);
    CHECK(selector.update(kQuiet, kLoud, 100) == Source::kBackup);
}

static void test_both_silent_on_the_backup_stays_there() {
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, kQuiet, kLoud, 3) == Source::kBackup);
    CHECK(run(selector, kQuiet, kQuiet, 20) == Source::kBackup);
    CHECK(selector.both_silent());
    CHECK(selector.switches() == 1);
}

static void test_return_waits_for_the_dwell_time_when_recovery_is_shorter() {
    SelectorConfig config;
    config.return_ms = 200;
    config.min_dwell_ms = 1000;
    SourceSelector selector{config};
    CHECK(run(selector, kQuiet, kLoud, 3) == Source::kBackup);
    CHECK(run(selector, kLoud, kLoud, 9) == Source::kBackup);  // 900 ms on the backup of 1000 ms
    CHECK(run(selector, kLoud, kLoud, 1) == Source::kPrimary);
    CHECK(selector.switches() == 2);
}
static void test_zero_recovery_time_never_returns_to_a_silent_primary() {
    SelectorConfig config;
    config.return_ms = 0;
    SourceSelector selector{config};
    CHECK(run(selector, kQuiet, kLoud, 3) == Source::kBackup);
    CHECK(run(selector, kQuiet, kLoud, 50) == Source::kBackup);  // the primary stays silent
    CHECK(selector.switches() == 1);
    CHECK(run(selector, kLoud, kLoud, 6) == Source::kPrimary);  // healthy again: back at once
}

static void test_zero_hold_time_is_silent_only_when_quiet() {
    SelectorConfig config;
    config.hold_ms = 0;
    SourceSelector selector{config};
    CHECK(run(selector, kLoud, kLoud, 50) == Source::kPrimary);
    CHECK(!selector.primary_silent());
    CHECK(!selector.backup_silent());
    CHECK(selector.switches() == 0);
    CHECK(run(selector, kQuiet, kLoud, 5) == Source::kBackup);
    CHECK(selector.primary_silent());
}

static void test_a_level_that_is_not_a_number_counts_as_quiet() {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    SourceSelector selector{SelectorConfig{}};
    CHECK(run(selector, nan, kLoud, 3) == Source::kBackup);
    CHECK(selector.primary_silent());
    CHECK(run(selector, nan, kLoud, 50) == Source::kBackup);
    CHECK(selector.switches() == 1);
}

// The counters of the selector stay full instead of starting again after 49 days.
static void test_counters_do_not_wrap() {
    SelectorConfig config;
    config.hold_ms = 0;
    SourceSelector selector{config};
    CHECK(selector.update(kLoud, kLoud, UINT32_MAX - 100U) == Source::kPrimary);
    CHECK(selector.update(kQuiet, kLoud, 1) == Source::kBackup);  // the dwell time is long past
    config.return_ms = 1000;
    SourceSelector back{config};
    CHECK(back.update(kQuiet, kLoud, 1) == Source::kBackup);
    CHECK(back.update(kLoud, kLoud, 400) == Source::kBackup);
    CHECK(back.update(kLoud, kLoud, UINT32_MAX) == Source::kPrimary);
    CHECK(back.switches() == 2);
}

int main() {
    test_counters_do_not_wrap();
    test_healthy_primary_stays();
    test_failover_after_the_hold_time();
    test_return_needs_the_whole_recovery_time();
    test_a_dip_restarts_the_recovery_time();
    test_both_silent_changes_nothing();
    test_flapping_primary_never_counts_as_silent();
    test_without_auto_return_the_backup_stays();
    test_failing_backup_returns_to_the_primary_even_without_auto_return();
    test_minimum_dwell_stops_a_quick_bounce();
    test_both_sources_dead_then_the_backup_comes_back();
    test_level_at_the_threshold_is_healthy();
    test_one_long_step_can_fail_over();
    test_zero_elapsed_time_changes_nothing();
    test_both_silent_on_the_backup_stays_there();
    test_return_waits_for_the_dwell_time_when_recovery_is_shorter();
    test_zero_recovery_time_never_returns_to_a_silent_primary();
    test_zero_hold_time_is_silent_only_when_quiet();
    test_a_level_that_is_not_a_number_counts_as_quiet();
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
