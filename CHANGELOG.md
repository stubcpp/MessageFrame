# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [1.1.3] - 2026-12-29

### Fixed

- A moved-from `HybridMessageMap` or `MessageFrame` in map mode dereferenced a
  null pointer on the next use. It is now left empty and usable.
- Moving keeps the `FrameConfig` reserve hint.
- Compiler warning about the member initialization order.

## [1.1.2] - 2026-12-22

### Fixed

- A parameter marked as a string whose value is not a string left a
  `ParameterValue` of type `String` without a constructed `std::string`; its
  destructor was undefined behavior. `deserialize()` now rejects such a frame
  cleanly.
- `deserialize()` limits element counts by the size of the frame and nesting to
  8 levels: a frame of a few bytes could make it request gigabytes of memory.
- No `memcpy` from/to a null pointer for an attachment without data.

## [1.1.1] - 2026-08-15

### Changed

- `MessageFrame` class marked `final` to forbid inheritance. The class has no
  virtual destructor and is designed as a value type, so inheriting from it
  was a potential undefined-behavior trap (deleting through a base pointer).
- `CMakeLists.txt` project version aligned to `1.1.1`.

## [1.1.0] - 2026-08-15

### Added

- Cross-format benchmark harness in `benchmarks/cross_format` — MessageFrame
  measured against protobuf, nlohmann/json, and msgpack-cxx on the same
  telemetry message. Optional build: `-DMSGFRAME_BUILD_CROSS_BENCHMARK=ON`.
- Cross-format comparison section in `README.md`.
- Cross-format results, per-phase timings, and wire sizes merged into
  `docs/performance.md`.
- Cross-Platform Compatibility Guide (`docs/cross_platform_compatibility.md`).

### Changed

- Quick-start example in `README.md` rewritten for readability.
- `CMakeLists.txt` project version aligned to `1.1.0`.

### Fixed

- Code examples and file paths in the docs.
