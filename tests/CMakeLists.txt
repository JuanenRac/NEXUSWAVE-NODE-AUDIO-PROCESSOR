# NEXUSWAVE-NODE-AUDIO-PROCESSOR host tests: the hardware-independent core, built with any C++17 compiler.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
cmake_minimum_required(VERSION 3.16)
project(nexuswave_node_audio_processor_host_tests CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wpedantic -Werror)

add_executable(test_core test_core.cpp)
add_executable(test_selector test_selector.cpp)

enable_testing()
add_test(NAME core COMMAND test_core)
add_test(NAME selector COMMAND test_selector)

# The common base (copied from NEXUSWAVE-FIRMWARE, see firmware_base.lock) on a simulated node.
add_executable(test_basics test_basics.cpp)
target_include_directories(test_basics PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core/base")
add_test(NAME basics COMMAND test_basics)

# The simulated readings and alarms the node gives to the server and to its panel.
add_executable(test_link_app test_link_app.cpp)
add_test(NAME link_app COMMAND test_link_app)

# The node's function: source choice, the processor copied from NEXUSWAVE-AUDIO-DSP (see audio_dsp.lock) and its profiles.
add_executable(test_processor_node test_processor_node.cpp)
target_include_directories(test_processor_node PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../core" "${CMAKE_CURRENT_SOURCE_DIR}/../core/dsp")
add_test(NAME processor_node COMMAND test_processor_node)
