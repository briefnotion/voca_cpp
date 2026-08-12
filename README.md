Language: [English](README.md), [Español](README.es.md), [Français](README.fr.md), [Deutsch](README.de.md), [日本語](README.ja.md), [中文](README.zh.md), [Corporate](README.corporate.md), [Cajun](README.cajun.md), [CyberPunk](README.cyberpunk.md)

# voca_cpp

**voca_cpp** is a small, self-contained C++ class for offline wake-word
detection and speech-to-text - the "ears" half of the olli assistant, the
sibling project to [`lira_cpp`](../lira_cpp) (the "voice" half,
text-to-speech).

Everything runs offline: mic capture via PortAudio, transcription via a
vendored [whisper.cpp](https://github.com/ggml-org/whisper.cpp) (ggml model,
CPU inference, or GPU via CUDA on NVIDIA hardware - see Building below). No
network access at runtime - only fetching the source (via CMake
FetchContent) and the model file needs it, both one-time setup steps.

`Voca` (`source/voca.hpp`/`source/voca.cpp`) handles wake-word detection,
sleep phrases, an interrupt phrase heard while paused, auto-sleep after 5
minutes of silence, and beep feedback - exposed as callbacks
(`onWake`/`onSleep`/`onInterrupt`/`onTranscript`), a
poll-style alternative for transcript text (`textAvailable()`/
`getNextLine()`), and a `pause()`/`resume()` pair for a caller (like olli's
audio_control) to mute listening while its own TTS is speaking. An exception
thrown inside a callback is caught and logged rather than crashing the host
program.

---

## Building

### 1. Install dependencies

On Debian/Ubuntu:

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config portaudio19-dev libasound2-dev
```

`portaudio19-dev` pulls in `libasound2-dev` as a dependency on most setups,
but both are listed since PortAudio's ALSA backend needs it directly too.
On other distros, install the equivalents (`portaudio-devel`/`alsa-lib-devel`
on Fedora, etc.) via your package manager.

### 2. (Optional but recommended) GPU acceleration

whisper.cpp runs on CPU by default, but transcription is **dramatically**
faster on an NVIDIA GPU - measured on this project's dev machine (i5-6600 CPU
vs. a GTX 1070), the same 45 seconds of audio went from ~48s to transcribe on
CPU down to ~1.1s on GPU (a ~43x speedup, real-time factor 1.06x -> 0.02x).
If you have an NVIDIA GPU, it's worth the one-time setup cost.

Check you have a driver installed first:

```bash
nvidia-smi   # should print your GPU name/driver version, not an error
```

If that works but `nvcc --version` fails, install the CUDA toolkit (this is
a few GB and can take several minutes):

```bash
sudo apt update
sudo apt install -y nvidia-cuda-toolkit
nvcc --version   # confirm it's now available
```

Nothing else to configure - `source/CMakeLists.txt` already sets
`GGML_CUDA=ON` unconditionally. If `nvcc`/CUDA aren't found at configure
time, CMake just builds the CPU backend instead (a few minutes faster to
build, but slow to run) - this repo doesn't need to know in advance whether
GPU support is available on the machine building it. The CUDA build itself
takes noticeably longer than CPU-only (~7-9 minutes vs. under a minute, on
this machine) since it's compiling ggml's CUDA kernels - that's a one-time
cost per clean build, not something you pay on every rebuild after touching
`voca.cpp`.

No GPU, or a non-NVIDIA one (AMD/Intel)? Nothing to do - it'll build and run
CPU-only automatically. whisper.cpp also has AMD (ROCm/HIP) and Intel
(SYCL) GPU backends upstream, just not wired into this project's
`CMakeLists.txt` - see [whisper.cpp's own
docs](https://github.com/ggml-org/whisper.cpp) if you want to add one.

**If you have a different NVIDIA GPU**, one thing to check:
`CMAKE_CUDA_ARCHITECTURES` in `source/CMakeLists.txt` is currently hardcoded
to `"61"` - the compute capability of the GTX 1070 this was built against.
A different card (different compute capability) either won't run the CUDA
build at all or won't be using it efficiently. Find your card's compute
capability (search "\<your GPU model\> compute capability", or check
[NVIDIA's list](https://developer.nvidia.com/cuda-gpus)) and update that
line, or set it to a list of common values (e.g. `"61;75;86"`) to cover more
hardware in one build at the cost of longer compile time.

### 3. Fetch the model and build

```bash
# One-time: fetch the ggml model voca_cpp transcribes with.
models/fetch-model.sh

cd build
./cmak.sh   # cmake -S ../source -B ../build .
./m         # make -j 8
```

Configure pulls whisper.cpp source via FetchContent (needs network) and, the
first time, downloads/compiles all of whisper.cpp/ggml from scratch,
including CUDA kernels if available (see above) - the whole thing can take
several minutes on a clean checkout. After that, network access is only
needed again if you delete `build/_deps` or bump the pinned whisper.cpp
version in `CMakeLists.txt`; incremental rebuilds after editing `voca.cpp`
itself are fast (a few seconds), since whisper.cpp/ggml don't need
recompiling again.

## Running the demo

```bash
build/voca_demo                       # uses models/ggml-small.en.bin by default
build/voca_demo /path/to/other.bin    # or point at a different ggml model
```

Say a wake phrase ("hey voca" - whisper often mishears the made-up word, so
wake detection accepts any word starting with "vo" right after "hey", which
covers the mishearings observed in testing: voka, volca, volka, volker,
vopa, vodka, volco, and any bare "voca"/"voka"), then speak normally; say a
sleep phrase ("sleep voca" or "stop listening") to go back to sleep.

Also accepts a few commands (type then Enter): `p` toggles "busy" to
simulate TTS speaking, for testing the interrupt phrase ("stop talking")
without needing olli in the loop; `w`/`s` force wake/asleep directly; Enter
alone shows current status; `q` quits (Ctrl-C also works).

Useful environment variables (mainly for tuning on a new machine):
- `VOCA_INPUT_DEVICE=<index>` - pin a specific PortAudio input device instead
  of relying on the system's ALSA/pipewire "default" (which isn't always the
  mic you expect - run the device list via any PortAudio tool to find indices).
- `VOCA_DEBUG=1` - print mic energy levels and phrase/transcription events to
  stderr, for tuning the energy-gate thresholds in voca.cpp against your
  room's ambient noise.

---

## Platform compatibility

| OS | Status |
|---|---|
| **Linux** | Supported - what this project is built and tested on. |
| **macOS** | Likely works, untested. PortAudio and whisper.cpp both support macOS natively, and `voca.cpp`'s use of `fork()`/`execlp()` (see below) is POSIX and works fine on macOS too. The one thing that would silently misbehave: the wake/sleep confirmation beep shells out to the Linux-specific `aplay` command (see `playBeepBlocking()` in `voca.cpp`), which doesn't exist on macOS - `execlp` would fail to find it and the beep just wouldn't play (no crash, no error logged currently), everything else would work. Swapping that one `execlp` call to macOS's built-in `afplay` (same argument shape) would close the gap. No CUDA on macOS (Apple deprecated NVIDIA GPU support years ago) - whisper.cpp supports Metal GPU acceleration there instead, just not wired into this project's `CMakeLists.txt`. |
| **Windows (native)** | Not supported as-is. `voca.cpp` uses POSIX-only APIs (`fork()`, `<unistd.h>`, `<sys/wait.h>`, `<fcntl.h>`) for the beep-playback mechanism, which don't exist on native Windows (MSVC/MinGW) - it won't compile without replacing that mechanism with something Windows-native (e.g. `CreateProcess` + the Windows multimedia API). PortAudio and whisper.cpp themselves both support Windows fine, so this is specifically about the beep implementation, not the rest of the pipeline. |
| **Windows (WSL)** | Supported - WSL is a real Linux environment, so this is the same as the Linux case. GPU passthrough for CUDA is possible under WSL2 but not something this project has tested. |

This mirrors the whole `olli` ecosystem's existing assumption, not something
new introduced here - `lira_cpp`/`tts.cpp` (the text-to-speech half) makes
the identical `fork()`/`execlp()`-to-a-CLI-tool choice (shelling out to
`espeak-ng`/`aplay`), so both halves of the "ears and voice" pair share the
same Linux-first design and the same porting path if that's ever needed.

---

## Using `Voca` in your own code

```cpp
#include "voca.hpp"
#include <iostream>

int main() {
    Voca::Callbacks callbacks;
    callbacks.onWake  = [](const std::string& trigger) { std::cout << "woke up (" << trigger << ")\n"; };
    callbacks.onSleep = []() { std::cout << "back asleep\n"; };
    // onInterrupt fires on "stop talking" while paused - e.g. stop your TTS here.

    Voca person_talking("models/ggml-small.en.bin", callbacks);
    if (!person_talking.start()) return 1;   // model or mic failed to load

    while (true) {
        while (person_talking.textAvailable()) {
            std::string words = person_talking.getNextLine();
            std::cout << "heard: " << words << "\n";   // one full utterance at a time
        }
        // ...your own loop's other work goes here...
    }
}
```

That's the whole surface for the common case: construct with callbacks for
the four events (wake/sleep/interrupt/transcript - all optional, wire up
only what you need), `start()` once, then either react to `onTranscript` as
it fires or poll `textAvailable()`/`getNextLine()` - both deliver the same
text, pick whichever fits your loop. Call `person_talking.pause()` while
your own TTS is speaking so Voca doesn't hear itself, `resume()` when it's
done. See the class-level comments in `voca.hpp` for the rest
(`isRunning()`, `wake()`/`sleep()` to force state manually, etc.).

---

## Source layout

```
source/
├── voca.hpp         Voca class declaration: public API + callbacks.
├── voca.cpp         Mic capture, energy-gate phrase segmentation, whisper.cpp
│                    transcription, and the wake/sleep/interrupt state machine.
├── main.cpp          Interactive demo entry point.
└── CMakeLists.txt    Build definition (voca library + voca_demo executable;
                       vendors whisper.cpp via FetchContent, links PortAudio).

models/
└── fetch-model.sh    Downloads the ggml model (not checked into git).

build/
├── cmak.sh          Shortcut: cmake -S ../source -B ../build .
└── m                Shortcut: make -j 8
```

---

## License

GNU General Public License v3.0 - see [LICENSE](LICENSE).
