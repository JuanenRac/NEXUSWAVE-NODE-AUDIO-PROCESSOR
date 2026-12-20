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

int main() {
    nexuswave::SilenceDetector detector(0.01F, 300);
    CHECK(!detector.update(0.0F, 200));
    CHECK(detector.update(0.0F, 100));
    CHECK(!detector.update(0.5F, 10));
    std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
