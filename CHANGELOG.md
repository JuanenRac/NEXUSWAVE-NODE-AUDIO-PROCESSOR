# Changelog

## [Unreleased]

- Project manifest: maturity `functional`, shown by the README files and the banner. Tried with automated tests and simulation, not on real hardware.
- Simulation `sim dropout`: the primary source comes and goes every 15 seconds, so the change to the backup and the return can be watched without touching anything.
- The simulated telemetry says for how many whole seconds the source in use has been the one (`active_for_s`).
- `source` on the serial port lists the simulated readings of the source selector, or says why there are none.
- Shared project tool: `ctest` runs with `--no-tests=error`, so a test build that registers no test fails instead of passing.
- The changelog is no longer merged with `merge=union`, which left entries repeated or in the wrong section.
- Common base copied from NEXUSWAVE-FIRMWARE: with `update_github` on, a button of the web panel looks for a newer release on GitHub at once and says how it went, in eight languages. Host tests only.
- No update and no roll back starts while the node says that a restart would cut something.
- Web panel of the node: every password field has a button that shows what is typed and hides it again.

- Common base copied from NEXUSWAVE-FIRMWARE: a warning is switched from the web panel only after a confirmation, and the settings for when a transmitter node takes the server as gone.
- DSP library copied from NEXUSWAVE-AUDIO-DSP 0.0.5: the RDS engine takes the settings keys of traffic messages (`tmc*`) and emergency warnings (`ews*`), off by default, and the rest of its changes. Checked with tests on a PC only; no receiver has been tried.

## [0.0.5] - Node settings grouped by area

- Common base copied from NEXUSWAVE-FIRMWARE: the settings of the web panel are grouped by area (the audio on the network among them) with names in eight languages, and everything that is on or off is chosen from a list. Tried on a PC, not on a board.

## [0.0.4] - Secure web panel, broker link and package updates

- At start, a stored profile that is put in use is no longer reported as unusable only because its name could not be written again.
- More tests: start with a store that cannot be written, and source choice with blocks shorter than a millisecond.
- The simulation can be switched on and off from the web panel by the signed-in administrator, not only from the serial port; off at every start and marked as simulated. `set panel_sim 0` closes it. Tried on a PC, not on a board.
- README (eight languages): the sections on what the repository does today and the number of automated tests are up to date.
- CI: a push starts the workflows only on `main`, so a pull request is no longer checked twice.
- SIMULATED readings on the chip (source in use, level of the two sources, source changes), off at every start and switched on from the serial port with `sim normal`, `backup` or `silence`: made-up levels go into the source selector of the node, and a silent source raises an alarm over MQTT. Shown in the web panel, marked as simulated, and published as `audio.source.status` when a period is set. The chip still takes no audio. Host tests; not run on a board.
- Common base copied from NEXUSWAVE-FIRMWARE: the web panel has a section with the readings and a new look in white, silver and blue.
- The locked copy of NEXUSWAVE-AUDIO-DSP is refreshed: a profile can turn `true_peak` on, so that the limiter holds the peaks between samples too (off by default). Host tests only; the chip image still processes no audio.
- Common base copied from NEXUSWAVE-FIRMWARE: the MQTT link can publish the readings of a node, off by default (`mqtt readings <ms>` on the serial port). This node measures nothing on the chip yet, so it publishes no reading.

## [0.0.3] - Secure web panel, broker link and package updates

- Common base copied from NEXUSWAVE-FIRMWARE: a package sent to the node arrives through the web panel (HTTPS, signed in) and the plain HTTP port 80 is gone; the address of the broker (`mqtt_uri`) is changed on the serial port only.
- Common base copied from NEXUSWAVE-FIRMWARE: a web panel over HTTPS, off by default, with a password set on the serial port and no factory password (status, settings, pin map, restart, eight languages), and the pin map of the board with every pin marked as not confirmed. Compiled, not run on a board.
- MQTT link of the common base (copied from NEXUSWAVE-FIRMWARE): capabilities, heartbeat and health reports, and orders checked (topic, envelope, destination, time limit), carried out once and answered with `ack`, `nack`, `done` or `failed`. TLS and an account are required unless `mqtt plaintext 1` or `mqtt anonymous 1` (serial port). New setting `ntp_server`, empty by default. The ESP32 client has not run on a board.
- The node takes `identify` and `restart`; its health report says that the audio processor is not on the chip.
- CodeQL workflow: newer pinned version of the CodeQL action.
- Common base of the nodes, copied from NEXUSWAVE-FIRMWARE: a node can add its own commands to the serial console.
### Changed

- Project manifest: `evidence` is now `simulator`, from `tests/test_basics.cpp` (the node base on a simulated node, `ctest`). The maturity does not change; nothing has run on hardware.
- The project manifest and the texts of the README files (eight languages) describe what the repository does today in place of calling it a skeleton.

- README (eight languages): the quick facts give the number of automated tests. The list of repositories includes NEXUSWAVE-IOS.
- Fixed: the source selector counted its waiting times in 32 bits of milliseconds that started again after about 49 days, which could hold back one switch; they now stay at the largest value. `profile load` answered "not loaded" for a profile that was in use but could not be remembered. Host tests of both.
- README (eight languages): say that the portable core uses the audio processor of NEXUSWAVE-AUDIO-DSP and that the board image processes no audio. The repository structure figure is up to date.
### Added

- The function of the node in the portable core (`core/processor_node.hpp`): the source selector feeds the audio processor of NEXUSWAVE-AUDIO-DSP (AGC, three-band compressor, look-ahead peak limiter, meters), with named profiles that are kept and loaded again, a safe profile by default and after a damaged one, and a small set of commands with the state as JSON (`docs/PROCESSING_CHAINS.md`). The processor is a copy held by `audio_dsp.lock` and `tools/sync_audio_dsp.py`. Host tests with made-up signals only: the chip image does not run it and no audio is read or written.
- The common base of the nodes, copied from NEXUSWAVE-FIRMWARE: settings that are kept, identity and status, signed updates by direct package or from GitHub (both off by default) and rollback, with tests on a simulated node (`docs/NODE_BASICS.md`). Nothing has been tried on hardware.
- Build workflow that packs the ESP32-P4 images unsigned, one per chip revision family (not run on a board).
- Waveshare ESP32-P4-ETH: Ethernet through its IP101 PHY with DHCP or a fixed address, settings changed on the serial port, a self-test that needs the PHY to answer, and the two ways of updating wired in (both off by default). Steps to write the board in `docs/FLASHING.md`. Not tried on the board.

## [0.0.2] - First release

- README (eight languages) and `docs/PROCESSING_CHAINS.md`: state the silence detector and source selector that exist, and that AUDIO-DSP is not used yet.
- Source redundancy in the portable core (`core/source_selector.hpp`): a selector between a primary and a backup source built on the silence detector. It fails over when the primary is silent and the backup is not, goes back after a configurable healthy time (or never, with automatic return off), ignores two silent sources and keeps a minimum dwell time so it does not flap. Simulated only: the levels are given by the caller and no real input has been read.
- Host tests of the selector (`tests/test_selector.cpp`): hold time, recovery time, a dip restarting the recovery, both sources silent, a flapping primary, automatic return off, a failing backup, minimum dwell and a backup coming back.
- More edge-case host tests: a level exactly at the threshold, steps with no elapsed time, a recovery restarting the hold time, a silence longer than a 32-bit counter, one long step failing over, both sources silent while on the backup, and a recovery time shorter than the dwell time.

- The project manifest states its level of evidence (`evidence`: `none`, nothing has been shown to work on a bench or in use) and whether the repository depends on hardware (`hardware_bound`: `true`).

### Fixed

- The silence detector with a hold time of zero no longer reports silence for a loud source, and a level that is not a number now counts as quiet. The selector no longer goes back to a silent primary when the recovery time is zero: it needs a primary that is above the threshold in that step. Host tests of all three cases.

### Changed

- The banner has the same composition as in the sister ecosystem: the emblem on the left, the name, the group and the technologies.
- The name and e-mail of the author are now in the file headers and in an author section of the README in the eight languages.
- The shared validator requires `evidence` and `hardware_bound` in the project manifest.
- The workflows use the newer pinned versions of the actions they call.

## [0.0.1]

- Repository skeleton: manifest, documentation in eight languages, shared checks and CI.
- Audio processing and source redundancy node: first minimal structure with its tests.
