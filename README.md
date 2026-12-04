# IROHA SYNTH ENGINE (ISE)

シンセサイザー製品群の共通研究・開発基盤。最初の製品は IROHA 8BIT（仮称）。既存の amp 空リポジトリを転用する。公開リポジトリのため、機密資料・市販音源・秘密鍵は禁止。

## Principles
- C++20 DSP core independent of JUCE; Windows x64 VST3 host adapter later.
- Products are separate build targets with unique plugin identifiers, state schemas and factory presets. No long-lived fork per product.
- Modern clean oscillators and hardware-authentic chip models must be separate implementations; no bitcrusher pretending to be hardware emulation.
- Real-time audio: no allocation, locks, file/network I/O in render paths. Prepare resources off audio thread.
- Research evidence, deterministic offline tests, listening, host validation, performance benchmarks before release.
- CIPI/MELON integration is planned, not connected yet. No autonomous research or VST3 build is claimed.

## Build (standalone DSP tests, no JUCE dependency)
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## Layout
- engine/core: shared DSP primitives
- products/8bit: first product specification
- tests: deterministic offline tests
- docs: research and architecture decisions

Status: foundation / experimental, not a released plugin.
