# Architecture and release gates

Core DSP has no GUI or host dependency. Planned layering: primitives -> voice engines -> fixed-capacity voice allocator / MIDI timeline -> product configuration -> JUCE adapter -> GUI. Keep parameter smoothing and sample-accurate event delivery explicit; parameter IDs and state migration belong to each product. Never share a mutable global synth instance between plugins. Build product variants from main, with separate identifiers and independently versioned releases. Keep third-party dependencies pinned and check licenses before distributing.

Initial core includes MIDI pitch, phase oscillator, saw/pulse PolyBLEP correction, deterministic LFSR primitive, linear ADSR. Triangle is not antialiased; raw is not a chip emulator. LFSR is one step per call; chip-specific clocks are future work. ADSR is configured before processing; no concurrent parameter mutation API yet.

Release gates (not achieved): measured aliasing/FFT against reference, frequency and amplitude error, envelope accuracy, block-size invariance, sample-offset MIDI, note lifecycle/sustain/pitch bend, stress/voice stealing without clicks, realtime allocation audit, state migration, CPU/memory benchmarks, pluginval and Cubase Windows x64 tests. Measure at 44.1/48/96/192 kHz and varied block lengths. Preserve golden render metadata and hashes; no copyrighted recordings without permission. CIPI research and MELON optimization must be gated by regressions and human review, not blindly merged.

Research sources:
- https://www.nesdev.org/wiki/NES_APU
- https://www.nesdev.org/wiki/APU_Mixer
- https://gbdev.io/pandocs/Audio_details.html
- https://docs.juce.com/master/classjuce_1_1AudioProcessor.html
- https://ieeexplore.ieee.org/document/4117934
- https://research.aalto.fi/en/publications/filter-based-oscillator-algorithms-for-virtual-analog-synthesis/

Next research: hardware clock/timer/register semantics, channel mixer and DAC measurements, authentic bandlimited resampling, modern oscillator alias comparison, MIDI scheduler, parameter smoothing, JUCE version/license pin and Windows builds.
