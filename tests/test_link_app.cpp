// NEXUSWAVE-NODE-AUDIO-PROCESSOR - host tests of the simulated readings and alarms of the node.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include <cstdio>
#include <string>

#include "../core/processor_link_app.hpp"

using namespace nexuswave;

static int failures = 0;
#define CHECK(x)                                             \
    do {                                                     \
        if (!(x)) {                                          \
            std::printf("FAIL line %d: %s\n", __LINE__, #x); \
            ++failures;                                      \
        }                                                    \
    } while (false)

int main() {
    std::uint64_t now = 1000;
    ProcessorLinkApp app([&now] { return now; });
    PanelView view;
    NodeReadings found;
    std::string answer;
    CHECK(!app.panel_view(view) && !app.readings(found));
    for (const NodeAlarm& alarm : app.alarms()) CHECK(!alarm.active);
    CHECK(app.command("sim normal", answer));
    now += 1000;
    CHECK(app.panel_view(view) && view.simulated && view.readings[0].value == "primary");
    CHECK(app.command("sim backup", answer));
    now += 1000;
    CHECK(app.alarms()[0].active && !app.alarms()[1].active);
    CHECK(app.readings(found) && found.simulated && found.type == "audio.source.status" && found.metrics[2].second == 1.0);
    CHECK(app.command("sim silence", answer));
    now += 1000;
    CHECK(app.alarms()[1].active);
    CHECK(app.command("sim off", answer) && !app.alarms()[1].active && !app.panel_view(view));
    CHECK(!app.command("status", answer));
    if (failures == 0) std::printf("link app tests passed\n");
    return failures == 0 ? 0 : 1;
}
