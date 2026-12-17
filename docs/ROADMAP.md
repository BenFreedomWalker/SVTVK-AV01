# SVTVK-AV01: Vulkan-compute AV1 encoder

## Goal

Encode ordinary video to AV1 (the FFmpeg codec name is `av1`) using Vulkan
compute on GPUs that expose Vulkan compute, including AMD Polaris / Radeon RX
470. The project is not limited to fixed-function AV1 hardware encoders.

## Hardware reality

The RX 470 predates AV1 fixed-function encoding. Vulkan support does not imply
AV1 video-encode support: the target is a software AV1 encoder whose parallel
work is implemented as Vulkan compute workloads. Initially, the CPU will handle
control flow and AV1 bitstream / entropy coding while the GPU accelerates
parallel pixel and block operations. CPU work can be reduced as the encoder
matures.

## Development stages

1. **Device probe** — enumerate Vulkan devices, compute queues, and optional
   Vulkan Video AV1 encode extensions. This is the current first milestone.
2. **Compute backend** — allocate GPU buffers, compile SPIR-V kernels, dispatch
   work, and validate readback against CPU reference results.
3. **AV1 primitives** — implement and test block transforms, quantization,
   intra prediction, and supporting pixel operations.
4. **First valid bitstream** — produce a decodable AV1 intra-only stream, then
   add inter prediction and motion estimation.
5. **Rate control and quality** — add configurable speed/quality presets,
   bitrate control, and objective quality/performance tests.
6. **FFmpeg integration** — expose the encoder through a maintained FFmpeg
   integration path and validate muxing to common containers.

## Design constraints

- C for the host implementation; Vulkan compute shaders for GPU kernels.
- No dependency on a proprietary GPU encoder SDK.
- Keep a CPU reference path for correctness and fallback.
- Do not claim hardware AV1 encoding merely because Vulkan is available.
- Every stage must produce testable output before the next stage is treated
  as complete.

## First milestone

Build and run `svtvk-probe`. It reports Vulkan devices, queue capabilities,
and whether the optional Vulkan Video AV1 encode extension is exposed. A
compute queue is sufficient to proceed with the compute-encoder path; the AV1
video-encode extension is not required.
