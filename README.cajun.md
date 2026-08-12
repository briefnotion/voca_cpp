Language: [English](README.md), [Español](README.es.md), [Français](README.fr.md), [Deutsch](README.de.md), [日本語](README.ja.md), [中文](README.zh.md), [Corporate](README.corporate.md), [Cajun](README.cajun.md), [CyberPunk](README.cyberpunk.md)

# voca_cpp - Dat Li'l Listenin' Machine, Cher

Awright now, gather 'round. **voca_cpp** is a li'l bitty self-contained C++
class dat listens for its name and writes down what you say, all without
needin' no internet, no sir. It's the "ears" half of the olli fam'ly, kin
to [`lira_cpp`](../lira_cpp) (dat's the "voice" half, talks right back
atcha).

Everythang runs offline, cher: microphone capture through PortAudio,
transcribin' through a li'l whisper.cpp we done packed right in (ggml
model, runs on your CPU, or on a NVIDIA GPU through CUDA if you got one -
see Buildin' down below). Ain't no network needed once it's runnin' - only
thing dat needs the internet is grabbin' the source code and the model
file, and dat's just a one-time thing.

`Voca` (`source/voca.hpp`/`source/voca.cpp`) handles listenin' for its
wake word, sleep phrases, an interrupt phrase it'll hear even while it's
paused, dozin' off on its own after 5 minutes of quiet, and a li'l beep so
you know it heard ya - all served up as callbacks
(`onWake`/`onSleep`/`onInterrupt`/`onTranscript`), plus a check-and-fetch
way to grab your transcribed words (`textAvailable()`/`getNextLine()`) if
callbacks ain't your style, and a `pause()`/`resume()` pair so whoever's
usin' it (like olli's audio_control) can hush Voca up while its own voice
is talkin'. If somethin' throws a fit inside one of your callbacks, it
gets caught and logged, don't take the whole program down with it.

---

## Buildin' It

### 1. Get your fixin's together

On Debian/Ubuntu:

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config portaudio19-dev libasound2-dev
```

`portaudio19-dev` usually drags `libasound2-dev` along wit' it on most
setups, but we list 'em both since PortAudio's ALSA side needs it direct
too. On other distros, grab the same thangs by whatever name your package
manager calls 'em (`portaudio-devel`/`alsa-lib-devel` on Fedora and such).

### 2. (Not required, but cher, you want dis) GPU boost

whisper.cpp runs on your CPU by default, but it goes **way** faster on a
NVIDIA GPU - we clocked it on the dev machine (i5-6600 CPU versus a GTX
1070), and dat same 45 seconds of talkin' went from ~48 seconds to
transcribe on the CPU down to ~1.1 seconds on the GPU. Dat's about 43
times faster, I garontee. If you got a NVIDIA card, it's worth the
one-time trouble to set up.

First check you got a driver on there:

```bash
nvidia-smi   # oughta print your GPU's name and driver version, not throw an error
```

If dat works but `nvcc --version` don't, go grab the CUDA toolkit (it's a
few gigs, might take a few minutes):

```bash
sudo apt update
sudo apt install -y nvidia-cuda-toolkit
nvcc --version   # make sure it's there now
```

Ain't nothin' else to fiddle with - `source/CMakeLists.txt` already turns
on `GGML_CUDA=ON` no matter what. If it can't find `nvcc`/CUDA when it's
settin' up, CMake just builds the CPU version instead (quicker to build,
slower to run) - this here repo don't need to know ahead of time if the
machine buildin' it's got a GPU or not. Buildin' with CUDA takes a good
bit longer than CPU-only, cher (about 7-9 minutes versus under a minute
on this machine), on account of it's compilin' ggml's CUDA kernels - dat's
a one-time cost per clean build, not somethin' you pay every time you
touch `voca.cpp` and rebuild.

Ain't got a GPU, or got one dat ain't NVIDIA (AMD/Intel)? Don't do nothin'
- it'll build and run CPU-only all by itself. whisper.cpp's got AMD
(ROCm/HIP) and Intel (SYCL) backends upstream too, just ain't wired into
dis project's `CMakeLists.txt` - go check [whisper.cpp's own
papers](https://github.com/ggml-org/whisper.cpp) if you wanna add one.

**If you got a different NVIDIA card**, one thang to check: the
`CMAKE_CUDA_ARCHITECTURES` line in `source/CMakeLists.txt` is set stuck on
`"61"` right now - dat's the compute capability of the GTX 1070 dis was
built against. A different card (different compute capability) either
won't run the CUDA build at all, or won't use it right. Go find your
card's compute capability (search "\<your GPU model\> compute
capability," or check [NVIDIA's own
list](https://developer.nvidia.com/cuda-gpus)) and fix dat line, or set
it to a whole list of common values (like `"61;75;86"`) to cover more
cards in one build, though dat'll take longer to compile.

### 3. Grab the model and build

```bash
# One time only: grab the ggml model voca_cpp uses to transcribe.
models/fetch-model.sh

cd build
./cmak.sh   # cmake -S ../source -B ../build .
./m         # make -j 8
```

Settin' up pulls whisper.cpp's source code through FetchContent (needs the
internet), and the first time, it downloads and compiles all of
whisper.cpp/ggml from scratch, CUDA kernels too if you got 'em (see up
above) - dat whole thing can take several minutes on a fresh checkout.
After dat, you only need the internet again if you go and delete
`build/_deps` or bump up the whisper.cpp version pinned in
`CMakeLists.txt`; rebuildin' after you edit `voca.cpp` itself is quick
(just a few seconds), 'cause whisper.cpp/ggml don't need recompilin'
again.

## Runnin' the Demo

```bash
build/voca_demo                       # uses models/ggml-small.en.bin by default
build/voca_demo /path/to/other.bin    # or point it at a different ggml model
```

Say your wake phrase ("hey voca" - whisper gets dis made-up word wrong a
lot, so wakin' up accepts any word startin' with "vo" right after "hey,"
which covers all the wrong hearin's we seen in testin': voka, volca,
volka, volker, vopa, vodka, volco, and just "voca"/"voka" by itself),
then talk regular; say a sleep phrase ("sleep voca" or "stop listenin'")
to put it back to bed.

It'll also take a few commands (type it, then hit Enter): `p` flips
"busy" on and off to pretend the voice is talkin', so you can test the
interrupt phrase ("stop talkin'") without needin' olli around; `w`/`s`
force it awake or asleep straight up; just Enter by itself shows you what
it's doin' right now; `q` quits (Ctrl-C works too).

Some handy environment variables (mostly for tunin' it up on a new
machine):
- `VOCA_INPUT_DEVICE=<number>` - pins down a particular PortAudio
  microphone instead of trustin' the system's ALSA/pipewire "default"
  (which ain't always the mic you're thinkin' of - run the device list
  with any PortAudio tool to find the numbers).
- `VOCA_DEBUG=1` - prints out mic energy levels and phrase/transcribin'
  events to stderr, for tunin' the energy-gate settings in voca.cpp to
  match how noisy your room is.

---

## What Platforms Dis Runs On

| OS | Status |
|---|---|
| **Linux** | Works good - dis is what it's built and tested on. |
| **macOS** | Probably works, ain't tested it. PortAudio and whisper.cpp both handle macOS just fine natively, and `voca.cpp` usin' `fork()`/`execlp()` (see below) is POSIX, works on macOS too. Only thing dat'd fail quiet-like: the wake/sleep beep calls the Linux-only `aplay` program (see `playBeepBlocking()` in `voca.cpp`), and macOS don't have dat - `execlp` couldn't find it and the beep just wouldn't play (no crashin', no error logged right now neither), everythang else would work fine. Swap dat `execlp` call for macOS's own `afplay` (same argument shape) and dat gap's closed. Ain't no CUDA on macOS (Apple quit on NVIDIA GPUs years back) - whisper.cpp handles Metal GPU speed-up over there instead, just ain't wired into dis project's `CMakeLists.txt`. |
| **Windows (native)** | Don't work as-is. `voca.cpp` uses POSIX-only stuff (`fork()`, `<unistd.h>`, `<sys/wait.h>`, `<fcntl.h>`) for playin' the beep, and native Windows (MSVC/MinGW) don't have none of dat - won't even compile without swappin' out for somethin' Windows-native (like `CreateProcess` and the Windows multimedia API). PortAudio and whisper.cpp themselves handle Windows just fine, so dis is only about the beep, not the rest of it. |
| **Windows (WSL)** | Works good - WSL's a real Linux setup under the hood, so it's the same as the Linux case. Passin' the GPU through for CUDA's possible under WSL2 but we ain't tested dat here. |

Dis here just follows what the whole `olli` family already does, ain't
nothin' new we thought up - `lira_cpp`/`tts.cpp` (the voice half) makes
the same `fork()`/`execlp()`-to-a-command-line-tool choice (callin' up
`espeak-ng`/`aplay`), so both halves of the "ears and voice" pair share
the same Linux-first way of doin' thangs, and the same road to portin' it
elsewhere if dat ever needs doin'.

---

## Usin' `Voca` in Your Own Program

```cpp
#include "voca.hpp"
#include <iostream>

int main() {
    Voca::Callbacks callbacks;
    callbacks.onWake  = [](const std::string& trigger) { std::cout << "woke up (" << trigger << ")\n"; };
    callbacks.onSleep = []() { std::cout << "back asleep\n"; };
    // onInterrupt fires on "stop talking" while it's paused - stop your own voice right here.

    Voca person_talking("models/ggml-small.en.bin", callbacks);
    if (!person_talking.start()) return 1;   // model or mic didn't load right

    while (true) {
        while (person_talking.textAvailable()) {
            std::string words = person_talking.getNextLine();
            std::cout << "heard: " << words << "\n";   // one whole thing said at a time
        }
        // ...whatever else your loop's gotta do goes right here...
    }
}
```

Dat's the whole thing for how folks'll use it most: build it up with
callbacks for the four thangs it does (wake/sleep/interrupt/transcript -
all optional, just hook up what you need), call `start()` once, then
either let `onTranscript` holler at you when it happens, or go check
`textAvailable()`/`getNextLine()` yourself - both give you the same
words, pick whichever fits your program better. Call
`person_talking.pause()` while your own voice is talkin' so Voca don't go
listenin' to itself, then `resume()` when it's done. Check the comments
up top of `voca.hpp` for the rest of it (`isRunning()`, `wake()`/`sleep()`
for forcin' the state yourself, and such).

---

## How the Code's Laid Out

```
source/
├── voca.hpp         The Voca class declaration: what's public, plus callbacks.
├── voca.cpp         Mic capture, cuttin' up phrases by energy level,
│                    whisper.cpp transcribin', and the wake/sleep/
│                    interrupt state machine.
├── main.cpp          Where the interactive demo starts up.
└── CMakeLists.txt    Build setup (voca library + voca_demo program;
                       grabs whisper.cpp through FetchContent, links up PortAudio).

models/
└── fetch-model.sh    Downloads the ggml model (don't get checked into git).

build/
├── cmak.sh          Shortcut: cmake -S ../source -B ../build .
└── m                Shortcut: make -j 8
```

---

## License

GNU General Public License v3.0 - see [LICENSE](LICENSE), cher.
