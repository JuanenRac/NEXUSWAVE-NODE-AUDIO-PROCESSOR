// NEXUSWAVE-NODE-AUDIO-PROCESSOR - tests of the core.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>

#include "../core/silence_detector.hpp"

static int failures = 0;
#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("FAIL line %d: %s\n", __LINE__, #condition); \
            ++failures; \
        } \
    } while (false)

static void test_level_at_the_threshold_is_not_quiet() {
    nexuswave::SilenceDetector detector(0.5F, 100);
    CHECK(!detector.update(0.5F, 1000));
    CHECK(detector.update(0.49F, 100));
}

static void test_zero_elapsed_time_adds_nothing() {
    nexuswave::SilenceDetector detector(0.01F, 100);
    CHECK(!detector.update(0.0F, 0));
    CHECK(!detector.update(0.0F, 99));
    CHECK(!detector.update(0.0F, 0));
    CHECK(detector.update(0.0F, 1));
}

static void test_recovery_restarts_the_hold_time() {
    nexuswave::SilenceDetector detector(0.01F, 300);
    CHECK(detector.update(0.0F, 300));
    CHECK(!detector.update(0.5F, 10));
    CHECK(!detector.update(0.0F, 299));
    CHECK(detector.update(0.0F, 1));
}

static void test_negative_level_counts_as_quiet() {
    nexuswave::SilenceDetector detector(0.01F, 300);
    CHECK(detector.update(-1.0F, 300));
}

static void test_long_silence_does_not_wrap_around() {
    // 3000000000 ms twice is 6000000000 ms: more than a 32-bit counter holds.
    nexuswave::SilenceDetector detector(0.01F, 4000000000U);
    CHECK(!detector.update(0.0F, 3000000000U));
    CHECK(detector.update(0.0F, 3000000000U));
}

int main() {
    nexuswave::SilenceDetector detector(0.01F, 300);
    CHECK(!detector.update(0.0F, 200));
    CHECK(detector.update(0.0F, 100));
    CHECK(!detector.update(0.5F, 10));
    test_level_at_the_threshold_is_not_quiet();
    test_zero_elapsed_time_adds_nothing();
    test_recovery_restarts_the_hold_time();
    test_negative_level_counts_as_quiet();
    test_long_silence_does_not_wrap_around();    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
