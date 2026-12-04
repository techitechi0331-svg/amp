# IROHA 8BIT 0.13 — release readiness audit
Evidence: core CI run 47401046479 (Windows and Linux success). Windows CSV artifact 15878335855 read in full: 240 rows, zero clipped samples, every finite flag true. Results for the fixed audit single-note 100-velocity, 0.5 s hold, 48 kHz condition:
| mode | RMS min dBFS | RMS max dBFS | spread dB | max chord sample peak dBFS |
|---|---:|---:|---:|---:|
| modern | -50.385135 | -42.000029 | 8.385106 | -22.146074 |
| NES NTSC | -36.008755 | -36.001156 | .007600 | -9.800243 |
| NES PAL | -36.009457 | -36.002486 | .006971 | -10.616184 |
| DMG | -36.008778 | -36.002788 | .005989 | -9.154994 |

This confirms the prior predicted RMS trim for the tested notes; not perceptual loudness or true peak, no independent listening. Core 0.11 headroom stress run 47399781185 both OS success: 360 scenarios, modern -1.91803 dBFS, chip -5.24803 dBFS. New 0.13 held-voice live edit tests passed on both OS. VST3 level 10 run 47401046332 still in progress at audit time. Do not trigger unnecessary VST3 rebuilds while waiting for validation; tests-only changes don't match its push paths.
New deterministic stress added to existing live-edit executable: all four engines x four rates, 16384 sample mixed MIDI/control timeline, two host block partitions, exact stereo equality, finite output, modern panic, reset silence, invalid channel atomic rejection and identical-buffer rejection. This new regression is pending CI.
## Release blockers
- Confirm current VST3 build and pluginval 10 completion. Earlier Level 5 passed 0.10; repeatedly superseded level 10 runs were cancelled, not failures.
- DAW/manual: Cubase scan and reopen project; sample rates and buffer sizes; automation playback, tempo changes, loop and transport stop/start; verify latency compensation; check all modes and GUI controls; screenshot actual UI.
- Preset management: exercise valid and invalid file load, save cancellation, editor reopen, corrupted/missing fields, cross-version migration; current parameter restore is not group-atomic. Stable automation indexing required before public release.
- Audition keys: atomic mask can miss very short taps between callbacks; chip preview shares host lane and modern preview shares MIDI channel 16. Verify mouse-up, editor close and host stop; design isolated preview route before release.
- Live editing: filter/vibrato currently smooth, other parameters on new notes. Arp structural controls currently reset playback; host BPM follows but transport/grid phase not synchronized. Gain/headroom can be exceeded by user boost/resonance or overlapping tails.
- DSP: duplicate note-off after stealing can affect newer voice; pathological tail overflow; authentic models approximate, no measured hardware reference or full APU register behavior; triangle DC hold intentional. Measure real host CPU and allocations, aliasing, true peak, preset listening. User's machine and host cannot be tested here.
- Distribution: verify JUCE license/third-party notices, versioned factory bank and package reproducibility. No release claim before above.
