// NEXUSWAVE-NODE-AUDIO-PROCESSOR - firmware entry point: the common base only; the node's own function is not on the chip yet.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

#include "nexuswave_platform.hpp"

extern "C" void app_main(void) {
    static nexuswave::NodeWithout node("audio_processor_not_on_chip");  // said in the health report
    nexuswave::esp::start_node("nexuswave-node-audio-processor", nexuswave::Settings{}, &node);
}
