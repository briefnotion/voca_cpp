Language: [English](README.md), [Español](README.es.md), [Français](README.fr.md), [Deutsch](README.de.md), [日本語](README.ja.md), [中文](README.zh.md), [Corporate](README.corporate.md), [Cajun](README.cajun.md), [CyberPunk](README.cyberpunk.md)

# voca_cpp // OFFLINE EARS, ZERO UPLINK

Jack it in, choom. **voca_cpp** is a stripped-down, self-contained C++
class that gives your rig a pair of ears - wake-word detection and
speech-to-text, running dark, no corpo servers listening in. It's the
"ears" half of the olli stack, running partner to
[`lira_cpp`](../lira_cpp) (the "voice" half - that's what talks back).

Everything runs offline. No exceptions. Mic capture through PortAudio,
transcription through a whisper.cpp instance baked right into the build
(ggml model, CPU-side inference, or GPU-side through CUDA if you're
packing NVIDIA silicon - see Build below). Zero network traffic once it's
live - only the source pull (via CMake FetchContent) and the model
download need a wire out, and both are one-time hits, never again after
that.

`Voca` (`source/voca.hpp`/`source/voca.cpp`) runs wake-word detection,
sleep phrases, an interrupt phrase it catches even mid-pause, auto-sleep
after 5 minutes of dead air, and a feedback tone so you know it's tracking
- all exposed through callbacks
(`onWake`/`onSleep`/`onInterrupt`/`onTranscript`), a poll-and-grab option
for transcript text if callbacks ain't your style
(`textAvailable()`/`getNextLine()`), and a `pause()`/`resume()` switch so
whatever's running the show (like olli's audio_control) can go dark on
listening while its own voice output is live. Something throws in a
callback? Caught, logged, the rig keeps running - no crash, no blackout.

---

## Build

### 1. Load your dependencies

On Debian/Ubuntu:

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config portaudio19-dev libasound2-dev
```

`portaudio19-dev` usually drags `libasound2-dev` in behind it on most
rigs, but both are listed since PortAudio's ALSA backend wants it direct
too. On other distros, grab the equivalents (`portaudio-devel`/
`alsa-lib-devel` on Fedora) through whatever package manager runs your
system.

### 2. (Optional, but you want this) GPU acceleration

whisper.cpp runs CPU-side by default, but transcription goes
**seriously** fast on an NVIDIA GPU - clocked on this project's dev rig
(i5-6600 CPU against a GTX 1070), the same 45 seconds of audio dropped
from ~48s to transcribe on CPU down to ~1.1s on GPU. That's a ~43x
speedup, real-time factor cutting from 1.06x to 0.02x. You're packing
NVIDIA hardware, this one-time setup pays for itself instantly.

Check you've got a driver installed first:

```bash
nvidia-smi   # should spit out your GPU name/driver version, not an error
```

That checks out but `nvcc --version` flatlines, pull the CUDA toolkit
(couple gigs, might eat a few minutes):

```bash
sudo apt update
sudo apt install -y nvidia-cuda-toolkit
nvcc --version   # confirm it's live
```

Nothing else to configure - `source/CMakeLists.txt` already flips
`GGML_CUDA=ON` no questions asked. `nvcc`/CUDA don't show up at configure
time, CMake just builds the CPU backend instead (faster build, slower
runtime) - this repo doesn't need advance intel on whether the build
machine's packing a GPU or not. The CUDA build itself burns noticeably
more time than CPU-only (~7-9 minutes versus under a minute on this
machine), compiling ggml's CUDA kernels - that's a one-time toll per
clean build, not something you pay every time you touch `voca.cpp` and
rebuild.

No GPU, or running non-NVIDIA silicon (AMD/Intel)? Nothing to do - it
builds and runs CPU-only automatic. whisper.cpp's got AMD (ROCm/HIP) and
Intel (SYCL) backends upstream too, just not wired into this project's
`CMakeLists.txt` - check [whisper.cpp's own
docs](https://github.com/ggml-org/whisper.cpp) if you want to patch one
in.

**Running different NVIDIA hardware**, one thing to check:
`CMAKE_CUDA_ARCHITECTURES` in `source/CMakeLists.txt` is hardcoded to
`"61"` right now - the compute capability of the GTX 1070 this build was
tuned against. Different card, different compute capability - either the
CUDA build won't run at all, or it won't run efficient. Find your card's
compute capability (search "\<your GPU model\> compute capability," or
pull [NVIDIA's own list](https://developer.nvidia.com/cuda-gpus)) and
patch that line, or set it to a list of common values (like
`"61;75;86"`) to cover more hardware in one build - costs you more
compile time though.

### 3. Pull the model, build

```bash
# One-time hit: pull the ggml model voca_cpp transcribes against.
models/fetch-model.sh

cd build
./cmak.sh   # cmake -S ../source -B ../build .
./m         # make -j 8
```

Configure pulls whisper.cpp source over FetchContent (needs a wire out),
and first run, it downloads and compiles all of whisper.cpp/ggml from
zero, CUDA kernels included if you've got 'em (see above) - whole thing
can burn several minutes on a clean checkout. After that, you're only
back online if you nuke `build/_deps` or bump the pinned whisper.cpp
version in `CMakeLists.txt`; rebuilds after touching `voca.cpp` itself
are fast (seconds), whisper.cpp/ggml don't need recompiling again.

## Run the Demo

```bash
build/voca_demo                       # defaults to models/ggml-small.en.bin
build/voca_demo /path/to/other.bin    # or point it at a different ggml model
```

Drop your wake phrase ("hey voca" - whisper mishears this made-up word
constantly, so wake detection takes any word starting "vo" right after
"hey," covering every misfire we've clocked in testing: voka, volca,
volka, volker, vopa, vodka, volco, plus bare "voca"/"voka" on its own),
then talk normal; drop a sleep phrase ("sleep voca" or "stop listening")
to put it back under.

Takes a few commands too (type it, hit Enter): `p` flips "busy" to fake
the voice output running, so you can test the interrupt phrase ("stop
talking") without olli in the loop; `w`/`s` force wake/sleep straight up;
Enter alone shows current status; `q` kills the session (Ctrl-C works
too).

Useful environment variables (mostly for tuning on new hardware):
- `VOCA_INPUT_DEVICE=<index>` - locks in a specific PortAudio input
  device instead of trusting the system's ALSA/pipewire "default" (which
  ain't always the mic you're expecting - run the device list through
  any PortAudio tool to find the indices).
- `VOCA_DEBUG=1` - dumps mic energy levels and phrase/transcription
  events to stderr, for tuning the energy-gate thresholds in voca.cpp
  against your room's ambient noise floor.

---

## Platform Compatibility

| OS | Status |
|---|---|
| **Linux** | Live and confirmed - what this whole build runs and tests on. |
| **macOS** | Should run, unconfirmed. PortAudio and whisper.cpp both support macOS native, and `voca.cpp`'s `fork()`/`execlp()` usage (below) is POSIX, runs clean on macOS too. One gap that fails silent: the wake/sleep confirmation tone shells out to the Linux-only `aplay` binary (see `playBeepBlocking()` in `voca.cpp`), and macOS doesn't run that - `execlp` won't find it, the tone just won't fire (no crash, no error logged currently), everything else stays operational. Swap that `execlp` call for macOS's native `afplay` (same argument shape) and the gap closes. No CUDA on macOS - Apple killed NVIDIA GPU support years back - whisper.cpp runs Metal GPU acceleration there instead, just not wired into this project's `CMakeLists.txt`. |
| **Windows (native)** | Dead on arrival. `voca.cpp` runs POSIX-only APIs (`fork()`, `<unistd.h>`, `<sys/wait.h>`, `<fcntl.h>`) for the tone-playback mechanism - none of that exists on native Windows (MSVC/MinGW). Won't compile without swapping that mechanism for something Windows-native (`CreateProcess` plus the Windows multimedia API). PortAudio and whisper.cpp both run Windows fine on their own - this gap's isolated to the tone implementation, not the rest of the pipeline. |
| **Windows (WSL)** | Live and confirmed - WSL's a real Linux kernel underneath, same as the Linux case. GPU passthrough for CUDA's possible under WSL2, just hasn't been tested here. |

This tracks an assumption already baked into the whole `olli` stack, not
something new bolted on here - `lira_cpp`/`tts.cpp` (the voice half)
makes the identical `fork()`/`execlp()`-to-a-CLI-tool call (shelling out
to `espeak-ng`/`aplay`), so both halves of the "ears and voice" pair run
the same Linux-first build and the same port path if that ever needs
walking.

---

## Running `Voca` In Your Own Rig

```cpp
#include "voca.hpp"
#include <iostream>

int main() {
    Voca::Callbacks callbacks;
    callbacks.onWake  = [](const std::string& trigger) { std::cout << "woke up (" << trigger << ")\n"; };
    callbacks.onSleep = []() { std::cout << "back asleep\n"; };
    // onInterrupt fires on "stop talking" mid-pause - kill your own voice output right here.

    Voca person_talking("models/ggml-small.en.bin", callbacks);
    if (!person_talking.start()) return 1;   // model or mic failed to load

    while (true) {
        while (person_talking.textAvailable()) {
            std::string words = person_talking.getNextLine();
            std::cout << "heard: " << words << "\n";   // one full line at a time
        }
        // ...rest of your loop's work runs here...
    }
}
```

That's the whole surface for the standard run: spin it up with callbacks
wired for the four events (wake/sleep/interrupt/transcript - all
optional, hook up only what you're using), fire `start()` once, then
either react on `onTranscript` as it hits, or poll
`textAvailable()`/`getNextLine()` - both deliver the same text, run
whichever fits your loop. Call `person_talking.pause()` while your own
voice output's live so Voca doesn't hear itself talking, `resume()` once
it's done. Check the class-level comments in `voca.hpp` for the rest
(`isRunning()`, `wake()`/`sleep()` to force state manual, and so on).

---

## Source Layout

```
source/
├── voca.hpp         Voca class declaration: public API + callbacks.
├── voca.cpp         Mic capture, energy-gate phrase segmentation, whisper.cpp
│                    transcription, and the wake/sleep/interrupt state machine.
├── main.cpp          Interactive demo entry point.
└── CMakeLists.txt    Build definition (voca library + voca_demo executable;
                       pulls whisper.cpp via FetchContent, links PortAudio).

models/
└── fetch-model.sh    Pulls the ggml model (not checked into git).

build/
├── cmak.sh          Shortcut: cmake -S ../source -B ../build .
└── m                Shortcut: make -j 8
```

---

## License

GNU General Public License v3.0 - see [LICENSE](LICENSE).
