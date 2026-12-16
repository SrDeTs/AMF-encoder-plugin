# AMF Encoder Plugin for DaVinci Resolve

AMD hardware video encoding plugin for DaVinci Resolve on Linux. The
implementation uses Blackmagic Design's official Codec Plugin API and accesses
AMD Advanced Media Framework (AMF) directly, without using FFmpeg as a backend.

## Current status

| Resolve codec | Pixel path | Advertised containers |
| --- | --- | --- |
| H.264 AMF 8-bit 4:2:0 | NV12 to NV12 | MP4, MOV, MKV |
| H.265 AMF 8-bit 4:2:0 | UYVY 4:2:2 to NV12 4:2:0 | MP4, MOV |
| H.265 AMF 10-bit 4:2:0 | RGB16 or 10-bit YUV to P010 | MP4, MOV |
| AV1 AMF 8-bit 4:2:0 | NV12 to NV12 | MP4, MOV, MKV |
| AV1 AMF 10-bit 4:2:0 | 10-bit input to P010 | MP4, MOV, MKV |

This is a video-only plugin. AAC, FLAC, and PCM audio are handled by Resolve or
by a separate audio plugin.

## Architecture

The plugin uses AMD AMF directly. It initializes an AMF Vulkan context and
sends NV12 or P010 surfaces to the GPU encoder. For HEVC, the plugin also builds
the `hvcC` record and converts packets to the format expected by MP4/QuickTime
muxers.

The plugin does not use or link FFmpeg. The AMF runtime (`libamfrt64.so.1`) is
loaded when an export starts. If it is missing, the plugin still appears in
Resolve and the export shows a message that says what is missing.

## Quality and performance

The defaults are chosen for exports, not streaming:

- **Rate control:** Quality VBR (QVBR) is the default. The quality level
  (1 to 51, lower is better, default 20) decides the quality, and the maximum
  bitrate only caps peaks. High Quality VBR, High Quality CBR, VBR, CBR and
  constant QP are also available.
- **Pre-analysis and look-ahead:** on by default (16 frames). The encoder looks
  at upcoming frames to spend bits better, detect scene cuts and apply spatial
  and temporal adaptive quantization.
- **Preset:** High Quality by default.
- **Keyframes:** one every 5 seconds by default (1, 2, 5 or 10 seconds).
- **H.264 B-frames:** up to 3 (default 2), with reference B-frames. RX 7000
  (VCN 4) has no B-frames in HEVC or AV1, so those codecs use I/P only.
- **H.264 High profile** and a level chosen from size, frame rate and bitrate.
  HEVC and AV1 also pick the right level and tier.
- **Colour:** the timeline's primaries, transfer, matrix and range are written
  into the bitstream (VUI / sequence header). HDR10 and HLG carry mastering
  display and MaxCLL/MaxFALL metadata when Resolve provides it. RGB16 to P010
  conversion uses the right matrix (BT.709, BT.601 or BT.2020) with 16-bit
  precision and a chroma filter.
- **Performance:** pixel conversion runs on several threads (half the cores, up
  to 8), the surface pool grows as the GPU needs it, and the output thread no
  longer keeps a core busy while waiting for the encoder.
- Maximum bitrate: 400 Mbps.

If the driver rejects a tool (pre-analysis, B-frames, QVBR), the plugin tries
again with fewer tools and writes what it used to the Resolve log. The export
does not fail because of it.

### Suggested settings

| Use | Codec | Rate control | Setting |
| --- | --- | --- | --- |
| Final 1080p file | AV1 10-bit or H.265 10-bit | Quality VBR | quality 18 to 22, max 40 Mbps |
| Final 4K file | AV1 10-bit or H.265 10-bit | Quality VBR | quality 18 to 22, max 100 Mbps |
| Upload with fixed bitrate | any | High Quality VBR | the site's target bitrate |
| Maximum compatibility | H.264 8-bit | Quality VBR | quality 18 to 20, 2 B-frames |

On RDNA 3 cards, AV1 and H.265 come close to NVENC at export bitrates. AMD's
H.264 is still weaker than Nvidia's, so prefer AV1 or H.265 when the target
accepts them.

## License

Original code by SrDeTs uses a permissive MIT-based license with third-party
exceptions. See [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

AMD AMF headers used during compilation retain their MIT notices and are
obtained from the system. Files originating from or derived from the Blackmagic
Design SDK remain subject to the applicable SDK terms. The project does not
incorporate or use GPL-licensed FFmpeg code.

## Requirements

- Linux x86-64
- DaVinci Resolve Studio
- AMD GPU with hardware support for the selected codec
- working AMD/Mesa driver
- AMD AMF runtime providing `libamfrt64.so.1` (only to export; not needed to build)
- `amf-headers` development package
- CMake 3.20 or newer
- C++20 compiler

On Arch Linux, CachyOS, and derivatives, install the AMF runtime from the AUR:

```bash
sudo pacman -S amf-headers
yay -S amf-amdgpu-pro
sudo ldconfig
```

The `amf-headers` package is required to build the plugin. The
`amf-amdgpu-pro` package provides the runtime required to load and use the
plugin in Resolve. Neither package replaces the other.

Confirm that the runtime is visible:

```bash
ldconfig -p | grep libamfrt64.so.1
```

The output should include a path similar to:

```text
libamfrt64.so.1 => /usr/lib/libamfrt64.so.1
```

## Build

```bash
cmake -S . -B build
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
```

Main artifact:

```text
build/amf_encoder_plugin.dvcp
```

The build also generates:

```text
build/amf_encoder_plugin.dvcp.bundle/Contents/Linux-x86-64/amf_encoder_plugin.dvcp
```

## Installation

Create the bundle and install the binary:

```bash
sudo install -d /opt/resolve/IOPlugins/amf_encoder_plugin.dvcp.bundle/Contents/Linux-x86-64
sudo install -m 755 build/amf_encoder_plugin.dvcp \
  /opt/resolve/IOPlugins/amf_encoder_plugin.dvcp.bundle/Contents/Linux-x86-64/amf_encoder_plugin.dvcp
```

### Removal

```bash
sudo rm -rf /opt/resolve/IOPlugins/amf_encoder_plugin.dvcp.bundle
```

## Linux behavior

The plugin defines `DISABLE_LSFG=1` before initializing AMF. This prevents the
runtime's internal LSFG layer from interfering with Vulkan context creation.

The warning below is emitted by Mesa and does not indicate an encoding failure:

```text
radv: RADV_PERFTEST=video_decode is deprecated
```

### Encoder does not appear

1. Confirm the `.dvcp` path and permissions.
2. Confirm `libamfrt64.so.1` with `ldconfig -p | grep libamfrt64`.
3. Fully restart Resolve.
4. Check `~/.local/share/DaVinciResolve/logs/ResolveDebug.txt` for a plugin loading failure.

### Export fails when opening the encoder

Look for `AMF encoder:` lines in `ResolveDebug.txt`. They show which
configuration was accepted or which property the driver rejected.

## Limitations

- No CPU fallback exists.
- HEVC/H.265 appears with the MP4 and MOV containers.
- HEVC/H.265 in MKV is unavailable.
- H.264 10-bit is unavailable.
- Actual HEVC, AV1, and P010 support depends on the AMD hardware and runtime.
- B-frames are only available in H.264 on current cards.
- The plugin encodes video and cannot control Resolve audio or muxer bugs.

## Support the project

Development can be supported through [SrDeTs on Ko-fi](https://ko-fi.com/srdets).

Donations are entirely voluntary. They do not constitute a purchase and do not
grant an additional license, warranty, support, development priority, or
exclusive access to features. Use and availability of the project do not
depend on a donation.
