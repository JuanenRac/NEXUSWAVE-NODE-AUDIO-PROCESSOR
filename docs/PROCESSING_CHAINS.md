# Processing chain

The node chooses between a primary and a backup source and puts the chosen one through the audio processor (`core/processor_node.hpp`). It has been tried only with host tests and made-up signals: no audio input or output of the board is read or written, and the chip image does not run this yet.

1. Source choice: a silence detector per source and a selector between them (`core/source_selector.hpp`). A source that delivers nothing, or only values that are not numbers, counts as silent. The change is immediate, without a cross-fade.
2. Audio processor: input gain, gated AGC, three-band compressor, output gain and a look-ahead peak limiter. It is the one of NEXUSWAVE-AUDIO-DSP, copied into `core/dsp/` and held by `audio_dsp.lock`; its stages and settings are described in its `docs/PROCESSOR.md`. Edit it there, never in the copy.

## Safe defaults

A new node uses the profile `safe`: only the limiter is on, at -1 dBFS. When the stored profile is missing or damaged the node stays on `safe` and says so.

## Profiles

`safe`, `speech` and `music` are built in and cannot be written over. Settings can be kept under other names, or received as profile text (`import`), which is checked before it is stored. Where they are kept is given by the platform (`ProfileStore`); on the chip that is not written yet, and `profile_file.hpp` of the copy serves programs on a computer.

## Commands and state

`ProcessorNode::command` takes `status`, `profile show`, `profile load <name>`, `profile save <name>` and `help`. `status` answers one JSON object: profile, active source, whether both are silent, changes of source, delay and the meters (input and output levels, AGC gain, reduction of each band and of the limiter, counters of bad input). Nothing is sent over the network yet and the serial console of the chip does not take these commands yet.

## Simulated readings on the chip

The chip takes no audio, so it measures nothing. To try the web panel, the alarms and the MQTT messages, `sim normal` on the serial port switches on made-up levels that go into the source selector: `backup` silences the primary source, `silence` both, `sim off` or a restart ends it. Everything that leaves the node is marked: the panel shows a warning, the telemetry carries `simulated`, the alarm codes begin with `sim_` and their message with `Simulated:`.
