# Signal quality milestone 0.3
- Triangle uses compact cubic integral of the existing PolyBLEP residual to correct slope changes. Raw waveforms remain unchanged; this is a polynomial approximation, not alias-free or authentic chip emulation.
- Linear trapezoidal state-variable filter with LP/HP/BP/notch and bypass, clamped frequency/Q, finite-input protection and tiny-state cleanup.
- Sample-count linear ramp for host-owned parameters. Master gain uses a 10 ms ramp; per-voice filter settings are captured at note-on, not live automation. No realtime allocation in these primitives.
- Coherent DFT test: 2048 samples, 48 kHz, bins 137/331/613, pulse duty 25%; non-harmonic bin power relative to fundamental, >=10 dB improvement over raw. Folded energy landing on harmonic bins is not captured; this is not a complete THD or audibility metric. Test LP/HP/notch response, filter finite output under changing coefficients, ramp timing at four sample rates.
- No CPU benchmark, oversampling, nonlinear circuit model or chip accuracy claim. Next: measured reference chip clocks, resampling and mixing, automated parameter events, broader FFT grid and performance measurement.

References:
https://research.spa.aalto.fi/publications/papers/dafx16-blamp/
https://cycfi.github.io/q/q/v1.6/reference/resonant/svf.html
https://docs.juce.com/master/classjuce_1_1SmoothedValue.html
