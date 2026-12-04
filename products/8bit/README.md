# IROHA 8BIT — product specification draft

Independent instrument VST3 target (not implemented yet). Two distinct modes:
- Authentic: NES 2A03/2A07 or Game Boy DMG profiles with chip-specific timers, duty sequencers, stepped amplitude, noise clocks, DAC/mixer and hardware channel constraints. Exact equivalence requires measured reference tests. NES DMC and Game Boy wave RAM require separate models.
- Modern: polyphonic MIDI instrument, selectable pulse duty, triangle, saw, noise, custom wave, ADSR, pitch slides, vibrato, arpeggio, drum presets and clean resampling. No hardware equivalence claim.

Prioritize fast workflow: preset -> play -> edit. Keep authentic constraints separate from modern features. No shared plugin identifier with future ANALOG/FM/WAVE products.
Milestone 1: core primitives; milestone 2: voice and MIDI; milestone 3: authentic chip models; milestone 4: host wrapper; milestone 5: presets/GUI; milestone 6: measured validation.
