# Changelog

## Unreleased

- Added Quality VBR, High Quality VBR and High Quality CBR rate controls;
  Quality VBR is the new default.
- Added pre-analysis with look-ahead, spatial/temporal adaptive quantization,
  keyframe interval and H.264 B-frame settings; High Quality preset by default.
- Added colour signalling (primaries, transfer, matrix, range) and HDR10/HLG
  metadata; RGB16 to P010 now follows the timeline matrix with 16-bit precision.
- H.264 now uses High profile with an automatic level and a complete `avcC`.
- HEVC and AV1 pick level and tier automatically.
- Fixed decode timestamps for H.264 streams with B-frames.
- Fixed AV1 `av1C` fields and removed temporal delimiters from AV1 samples.
- Multi-threaded pixel conversion, a growing surface pool and an output thread
  that no longer busy-waits.
- Raised the bitrate limit to 400 Mbps.
- The encoder retries with fewer tools when the driver rejects one.
- The AMF runtime is loaded at export time instead of being linked.

## 0.1.0 - 2026-08-11

- Added AMD AMF HEVC Main and Main 10 encoding for MP4 and MOV.
- Added HEVC `hvcC` configuration and length-prefixed MP4/QuickTime samples.
- Added optimized RGB16 to P010 conversion for Resolve Main 10 input.
- Added automatic Release builds and conversion/configuration tests.
- Validated HEVC Main and Main 10 with MP4 and MOV; MKV remains hidden.
