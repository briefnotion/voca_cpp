Language: [English](README.md), [Español](README.es.md), [Français](README.fr.md), [Deutsch](README.de.md), [日本語](README.ja.md), [中文](README.zh.md), [Corporate](README.corporate.md), [Cajun](README.cajun.md), [CyberPunk](README.cyberpunk.md)

# voca_cpp: An Offline Wake-Word & Speech-Recognition Enablement Layer

## Executive Summary

**voca_cpp** is a lightweight, self-contained C++ solution that delivers
on-device wake-word detection and speech-to-text capability - the "ears"
component of the olli assistant offering, and a sibling deliverable to
[`lira_cpp`](../lira_cpp) (the "voice" component, text-to-speech).

This solution operates entirely offline: microphone ingestion via
PortAudio, transcription via an embedded
[whisper.cpp](https://github.com/ggml-org/whisper.cpp) instance (ggml
model, CPU inference, with optional GPU acceleration via CUDA on qualifying
NVIDIA hardware - see the Build Procedure section below). Zero runtime
network dependency - source acquisition (via CMake FetchContent) and model
acquisition are the only steps requiring connectivity, and both are
one-time setup activities.

The `Voca` component (`source/voca.hpp`/`source/voca.cpp`) delivers
wake-word detection, sleep-phrase handling, an interrupt phrase actionable
while paused, automatic sleep after 5 minutes of inactivity, and audible
feedback tones - all exposed via a callback interface
(`onWake`/`onSleep`/`onInterrupt`/`onTranscript`), a polling-based
alternative for transcript retrieval (`textAvailable()`/`getNextLine()`),
and a `pause()`/`resume()` control pair enabling the calling application
(e.g. olli's audio_control component) to suppress listening while its own
text-to-speech output is active. Exceptions raised within a callback are
captured and logged rather than propagating and terminating the host
application - a reliability guarantee applicable across the integration
surface.

---

## Build Procedure

### Phase 1: Dependency Provisioning

On Debian/Ubuntu environments:

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config portaudio19-dev libasound2-dev
```

`portaudio19-dev` typically pulls `libasound2-dev` as a transitive
dependency in most configurations; both are enumerated here as PortAudio's
ALSA backend also consumes it directly. On alternative distributions,
provision the equivalent packages (`portaudio-devel`/`alsa-lib-devel` on
Fedora, etc.) via the applicable package manager.

### Phase 2 (Optional, Strongly Recommended for Performance-Sensitive Deployments): GPU Acceleration

whisper.cpp executes on CPU by default; however, transcription throughput
is **substantially** improved on NVIDIA GPU hardware. Benchmarking on this
project's development environment (i5-6600 CPU vs. GTX 1070 GPU)
demonstrated a reduction in transcription time for a 45-second audio
sample from ~48 seconds (CPU) to ~1.1 seconds (GPU) - a ~43x throughput
improvement, real-time factor improving from 1.06x to 0.02x. Organizations
with access to qualifying NVIDIA hardware should strongly consider this
one-time configuration investment.

Confirm driver provisioning as a prerequisite:

```bash
nvidia-smi   # should return GPU identification/driver version, not an error condition
```

Should this succeed while `nvcc --version` fails, provision the CUDA
toolkit (multi-gigabyte download, multi-minute installation window):

```bash
sudo apt update
sudo apt install -y nvidia-cuda-toolkit
nvcc --version   # confirms availability
```

No further configuration action items exist - `source/CMakeLists.txt`
unconditionally sets `GGML_CUDA=ON` at the infrastructure level. In
scenarios where `nvcc`/CUDA are not detected at configure time, CMake
automatically falls back to the CPU backend (a faster build, at the cost
of degraded runtime performance) - this repository is architected to
require no advance knowledge of the target build environment's GPU
capabilities. Note that the CUDA build path carries materially higher
build-time overhead than CPU-only (~7-9 minutes vs. sub-minute on this
environment), attributable to ggml CUDA kernel compilation - this is a
one-time cost per clean build, not a recurring cost incurred on subsequent
`voca.cpp` rebuilds.

Stakeholders without GPU hardware, or with non-NVIDIA hardware (AMD/Intel):
no action required - the build and runtime will default to CPU-only
operation automatically. whisper.cpp's upstream project additionally
maintains AMD (ROCm/HIP) and Intel (SYCL) backend support, though these
are not currently integrated into this project's `CMakeLists.txt` -
consult [whisper.cpp's upstream
documentation](https://github.com/ggml-org/whisper.cpp) to evaluate
integration.

**For stakeholders operating alternative NVIDIA GPU hardware**: a
configuration item requiring attention: `CMAKE_CUDA_ARCHITECTURES` in
`source/CMakeLists.txt` is currently hardcoded to `"61"` - the compute
capability value corresponding to the GTX 1070 reference hardware used in
this project's validation. Deployment on a different card (differing
compute capability) will either fail to execute the CUDA build path
entirely, or will operate at suboptimal efficiency. Stakeholders should
identify their hardware's compute capability value (via targeted search or
consultation of [NVIDIA's published
reference](https://developer.nvidia.com/cuda-gpus)) and update this
configuration value accordingly, or specify a multi-value list (e.g.
`"61;75;86"`) to support a broader hardware matrix within a single build
artifact, at the cost of extended build duration.

### Phase 3: Model Acquisition and Build Execution

```bash
# One-time action item: acquire the ggml model voca_cpp transcribes against.
models/fetch-model.sh

cd build
./cmak.sh   # cmake -S ../source -B ../build .
./m         # make -j 8
```

The configuration phase acquires whisper.cpp source via FetchContent
(network dependency) and, on initial execution, performs a full
whisper.cpp/ggml build from source, inclusive of CUDA kernel compilation
where applicable (see above) - this end-to-end process may require several
minutes on a clean checkout. Subsequent network dependency is limited to
scenarios involving deletion of `build/_deps` or a version bump to the
pinned whisper.cpp reference in `CMakeLists.txt`; incremental rebuilds
following `voca.cpp` modifications execute rapidly (single-digit seconds),
as whisper.cpp/ggml recompilation is not triggered.

## Demonstration Application Execution

```bash
build/voca_demo                       # defaults to models/ggml-small.en.bin
build/voca_demo /path/to/other.bin    # or specify an alternative ggml model
```

Issue a wake phrase ("hey voca" - whisper frequently misrecognizes this
non-dictionary term, so wake-word detection accepts any token beginning
with "vo" immediately following "hey," which addresses the misrecognition
patterns identified during validation testing: voka, volca, volka,
volker, vopa, vodka, volco, as well as standalone "voca"/"voka" tokens),
then proceed with normal speech; issue a sleep phrase ("sleep voca" or
"stop listening") to return to sleep state.

The demonstration application additionally supports several command
inputs (type, then Enter): `p` toggles "busy" state to simulate active
text-to-speech output, enabling validation of the interrupt phrase ("stop
talking") without requiring olli integration; `w`/`s` force wake/sleep
state transitions directly; Enter alone displays current state; `q`
terminates the session (Ctrl-C is also supported).

Relevant environment variable configuration options (primarily applicable
to new-environment tuning exercises):
- `VOCA_INPUT_DEVICE=<index>` - pins a specific PortAudio input device
  rather than relying on the system's ALSA/pipewire "default"
  configuration (which does not reliably correspond to the intended
  microphone) - execute a device enumeration via any PortAudio-based
  utility to identify applicable index values.
- `VOCA_DEBUG=1` - outputs microphone energy-level and phrase/transcription
  event data to stderr, supporting energy-gate threshold tuning in
  voca.cpp against environment-specific ambient noise conditions.

---

## Platform Compatibility Matrix

| Operating System | Status |
|---|---|
| **Linux** | Fully Supported - the reference build/validation environment for this deliverable. |
| **macOS** | Anticipated Compatible, Not Yet Validated. PortAudio and whisper.cpp both maintain native macOS support, and `voca.cpp`'s use of `fork()`/`execlp()` (detailed below) is POSIX-compliant and functions equivalently on macOS. One identified gap: the wake/sleep confirmation tone invokes the Linux-specific `aplay` utility (see `playBeepBlocking()` in `voca.cpp`), which is not present on macOS - `execlp` would fail to resolve this dependency and the tone simply would not play (no failure state, no error logging in the current implementation); all other functionality would remain operational. Substituting that `execlp` invocation for macOS's native `afplay` utility (equivalent argument structure) would close this gap. CUDA is not available on macOS (NVIDIA GPU support was deprecated by Apple in prior product generations) - whisper.cpp supports Metal-based GPU acceleration as an alternative on that platform, though this is not currently integrated into this project's `CMakeLists.txt`. |
| **Windows (Native)** | Not Currently Supported. `voca.cpp` leverages POSIX-exclusive APIs (`fork()`, `<unistd.h>`, `<sys/wait.h>`, `<fcntl.h>`) for the tone-playback mechanism, which are unavailable under native Windows (MSVC/MinGW) - compilation will not succeed without substituting this mechanism for a Windows-native equivalent (e.g. `CreateProcess` in conjunction with the Windows multimedia API stack). PortAudio and whisper.cpp themselves both maintain robust Windows support, so this compatibility gap is isolated specifically to the tone-playback implementation, not the broader processing pipeline. |
| **Windows (WSL)** | Fully Supported. WSL constitutes a genuine Linux runtime environment, rendering this equivalent to the Linux compatibility case. GPU passthrough for CUDA workloads is achievable under WSL2, though this has not been validated as part of this project's test coverage. |

This compatibility posture is consistent with an existing assumption
across the broader `olli` solution ecosystem, not a novel constraint
introduced at this layer - `lira_cpp`/`tts.cpp` (the text-to-speech
component) makes an equivalent `fork()`/`execlp()`-to-CLI-tool
architectural decision (invoking `espeak-ng`/`aplay`), such that both
halves of the "ears and voice" solution pairing share a consistent
Linux-first design posture and an equivalent portability roadmap should
that requirement materialize.

---

## Integration Guide: `Voca` Within Your Application

```cpp
#include "voca.hpp"
#include <iostream>

int main() {
    Voca::Callbacks callbacks;
    callbacks.onWake  = [](const std::string& trigger) { std::cout << "woke up (" << trigger << ")\n"; };
    callbacks.onSleep = []() { std::cout << "back asleep\n"; };
    // onInterrupt fires on "stop talking" while paused - suspend your TTS output here.

    Voca person_talking("models/ggml-small.en.bin", callbacks);
    if (!person_talking.start()) return 1;   // model or microphone provisioning failure

    while (true) {
        while (person_talking.textAvailable()) {
            std::string words = person_talking.getNextLine();
            std::cout << "heard: " << words << "\n";   // one complete utterance per retrieval
        }
        // ...your application's remaining processing logic executes here...
    }
}
```

This represents the complete integration surface for standard deployment
scenarios: instantiate with callbacks configured against the four
supported event types (wake/sleep/interrupt/transcript - all optional,
wire only what your integration requires), invoke `start()` once, then
either action `onTranscript` reactively as it fires, or poll via
`textAvailable()`/`getNextLine()` - both delivery mechanisms surface
identical text content, select whichever best aligns with your
application's control-flow architecture. Invoke `person_talking.pause()`
while your own text-to-speech output is active to prevent Voca from
processing its own audio output, and `resume()` upon completion. Consult
the class-level documentation comments in `voca.hpp` for additional
interface details (`isRunning()`, `wake()`/`sleep()` for manual state
override, etc.).

---

## Source Code Organization

```
source/
├── voca.hpp         Voca class declaration: public interface + callback definitions.
├── voca.cpp         Microphone capture, energy-gate phrase segmentation,
│                    whisper.cpp transcription integration, and the
│                    wake/sleep/interrupt state management logic.
├── main.cpp          Interactive demonstration application entry point.
└── CMakeLists.txt    Build configuration (voca library + voca_demo
                       executable deliverables; acquires whisper.cpp via
                       FetchContent, links PortAudio dependency).

models/
└── fetch-model.sh    Model acquisition script (ggml model artifact is not
                       version-controlled within this repository).

build/
├── cmak.sh          Convenience wrapper: cmake -S ../source -B ../build .
└── m                Convenience wrapper: make -j 8
```

---

## Licensing

GNU General Public License v3.0 - refer to [LICENSE](LICENSE) for
complete terms.
