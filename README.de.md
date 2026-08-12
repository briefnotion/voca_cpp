Language: [English](README.md), [Español](README.es.md), [Français](README.fr.md), [Deutsch](README.de.md), [日本語](README.ja.md), [中文](README.zh.md), [Corporate](README.corporate.md), [Cajun](README.cajun.md), [CyberPunk](README.cyberpunk.md)

# voca_cpp

**voca_cpp** ist eine kleine, in sich geschlossene C++-Klasse für die
Offline-Erkennung von Aktivierungswörtern und Sprache-zu-Text - die
„Ohren"-Hälfte des olli-Assistenten, das Schwesterprojekt zu
[`lira_cpp`](../lira_cpp) (die „Stimme"-Hälfte, Text-zu-Sprache).

Alles läuft offline: Mikrofonaufnahme über PortAudio, Transkription über
ein mitgeliefertes [whisper.cpp](https://github.com/ggml-org/whisper.cpp)
(ggml-Modell, CPU-Inferenz oder GPU über CUDA auf NVIDIA-Hardware - siehe
Kompilieren unten). Kein Netzwerkzugriff zur Laufzeit - nur das Herunterladen
des Quellcodes (über CMake FetchContent) und die Modelldatei benötigen ihn,
beides einmalige Einrichtungsschritte.

`Voca` (`source/voca.hpp`/`source/voca.cpp`) übernimmt die Erkennung des
Aktivierungsworts, Ruhephrasen, eine Unterbrechungsphrase, die während der
Pause gehört wird, automatisches Einschlafen nach 5 Minuten Stille und ein
akustisches Signal - bereitgestellt als Callbacks
(`onWake`/`onSleep`/`onInterrupt`/`onTranscript`), eine Poll-Alternative
für transkribierten Text (`textAvailable()`/`getNextLine()`) und ein
`pause()`/`resume()`-Paar, mit dem der Aufrufer (wie olli's audio_control)
das Zuhören stummschaltet, während die eigene Sprachausgabe spricht. Eine
Ausnahme, die innerhalb eines Callbacks geworfen wird, wird abgefangen und
protokolliert, statt das Hostprogramm zum Absturz zu bringen.

---

## Kompilieren

### 1. Abhängigkeiten installieren

Unter Debian/Ubuntu:

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config portaudio19-dev libasound2-dev
```

`portaudio19-dev` zieht `libasound2-dev` auf den meisten Systemen als
Abhängigkeit nach sich, aber beide werden aufgeführt, da das
ALSA-Backend von PortAudio es auch direkt benötigt. Auf anderen
Distributionen die Äquivalente installieren (`portaudio-devel`/
`alsa-lib-devel` unter Fedora usw.) über den jeweiligen Paketmanager.

### 2. (Optional, aber empfohlen) GPU-Beschleunigung

whisper.cpp läuft standardmäßig auf der CPU, aber die Transkription ist auf
einer NVIDIA-GPU **dramatisch** schneller - gemessen auf dem
Entwicklungsrechner dieses Projekts (i5-6600-CPU gegenüber einer GTX 1070)
sank die Transkriptionszeit für dieselben 45 Sekunden Audio von ~48s auf
der CPU auf ~1,1s auf der GPU (eine ~43-fache Beschleunigung, Echtzeitfaktor
1,06x -> 0,02x). Wer eine NVIDIA-GPU hat, für den lohnt sich der einmalige
Einrichtungsaufwand.

Zuerst prüfen, ob ein Treiber installiert ist:

```bash
nvidia-smi   # sollte Name/Treiberversion der GPU ausgeben, keinen Fehler
```

Wenn das funktioniert, aber `nvcc --version` fehlschlägt, das CUDA-Toolkit
installieren (das sind einige GB und kann mehrere Minuten dauern):

```bash
sudo apt update
sudo apt install -y nvidia-cuda-toolkit
nvcc --version   # bestätigt, dass es jetzt verfügbar ist
```

Sonst ist nichts zu konfigurieren - `source/CMakeLists.txt` setzt bereits
bedingungslos `GGML_CUDA=ON`. Werden `nvcc`/CUDA beim Konfigurieren nicht
gefunden, baut CMake einfach stattdessen das CPU-Backend (ein paar Minuten
schneller zu kompilieren, aber langsam in der Ausführung) - dieses
Repository muss vorher nicht wissen, ob auf der kompilierenden Maschine
GPU-Unterstützung verfügbar ist. Der CUDA-Build selbst dauert spürbar
länger als reines CPU (~7-9 Minuten gegenüber unter einer Minute auf
dieser Maschine), da dabei ggmls CUDA-Kernel kompiliert werden - das ist
ein einmaliger Aufwand pro sauberem Build, nicht etwas, das bei jedem
Neubau nach einer Änderung an `voca.cpp` anfällt.

Keine GPU, oder eine Nicht-NVIDIA-GPU (AMD/Intel)? Nichts zu tun - es wird
automatisch CPU-only gebaut und ausgeführt. whisper.cpp hat außerdem
AMD- (ROCm/HIP) und Intel- (SYCL) GPU-Backends im Original-Repository, nur
sind sie nicht in das `CMakeLists.txt` dieses Projekts eingebunden - siehe
[whisper.cpps eigene
Dokumentation](https://github.com/ggml-org/whisper.cpp), falls eines
hinzugefügt werden soll.

**Wer eine andere NVIDIA-GPU hat**, sollte Folgendes prüfen:
`CMAKE_CUDA_ARCHITECTURES` in `source/CMakeLists.txt` ist derzeit fest auf
`"61"` gesetzt - die Compute Capability der GTX 1070, gegen die dies
gebaut wurde. Eine andere Karte (andere Compute Capability) führt den
CUDA-Build entweder gar nicht aus oder nutzt ihn nicht effizient. Die
Compute Capability der eigenen Karte finden (nach „\<GPU-Modell\> compute
capability" suchen, oder die [NVIDIA-Liste](https://developer.nvidia.com/cuda-gpus)
prüfen) und diese Zeile aktualisieren, oder auf eine Liste gängiger Werte
setzen (z. B. `"61;75;86"`), um mehr Hardware in einem Build abzudecken,
auf Kosten längerer Kompilierzeit.

### 3. Modell herunterladen und kompilieren

```bash
# Einmalig: das ggml-Modell herunterladen, mit dem voca_cpp transkribiert.
models/fetch-model.sh

cd build
./cmak.sh   # cmake -S ../source -B ../build .
./m         # make -j 8
```

Die Konfiguration lädt den Quellcode von whisper.cpp über FetchContent
herunter (benötigt Netzwerk) und kompiliert beim ersten Mal komplett
whisper.cpp/ggml von Grund auf, einschließlich der CUDA-Kernel, falls
verfügbar (siehe oben) - das Ganze kann bei einem sauberen Checkout
mehrere Minuten dauern. Danach wird wieder Netzwerkzugriff benötigt, wenn
`build/_deps` gelöscht oder die festgelegte whisper.cpp-Version in
`CMakeLists.txt` geändert wird; inkrementelle Neubauten nach Bearbeitung
von `voca.cpp` selbst sind schnell (wenige Sekunden), da whisper.cpp/ggml
nicht neu kompiliert werden müssen.

## Die Demo ausführen

```bash
build/voca_demo                       # verwendet standardmäßig models/ggml-small.en.bin
build/voca_demo /pfad/zu/anderem.bin  # oder auf ein anderes ggml-Modell zeigen
```

Ein Aktivierungswort sagen („hey voca" - whisper versteht das erfundene
Wort oft falsch, daher akzeptiert die Aktivierungserkennung jedes Wort, das
direkt nach „hey" mit „vo" beginnt, was die im Test beobachteten
Fehlhörungen abdeckt: voka, volca, volka, volker, vopa, vodka, volco, sowie
jedes einzelne „voca"/„voka"), dann normal weitersprechen; eine
Ruhephrase sagen („sleep voca" oder „stop listening"), um wieder
einzuschlafen.

Akzeptiert außerdem ein paar Befehle (eingeben, dann Enter): `p` schaltet
„busy" um, um zu simulieren, dass die Sprachausgabe spricht, um die
Unterbrechungsphrase („stop talking") zu testen, ohne olli einzubeziehen;
`w`/`s` erzwingen direkt Aufwachen/Einschlafen; Enter allein zeigt den
aktuellen Status; `q` beendet (Strg-C funktioniert auch).

Nützliche Umgebungsvariablen (hauptsächlich zum Feinabstimmen auf einer
neuen Maschine):
- `VOCA_INPUT_DEVICE=<Index>` - legt ein bestimmtes PortAudio-Eingabegerät
  fest, statt sich auf das ALSA/pipewire-„default" des Systems zu
  verlassen (das nicht immer das erwartete Mikrofon ist - die
  Geräteliste mit einem beliebigen PortAudio-Werkzeug ausgeben, um die
  Indizes zu finden).
- `VOCA_DEBUG=1` - gibt Mikrofon-Energiepegel und Phrasen-/
  Transkriptionsereignisse auf stderr aus, um die Schwellenwerte der
  Energie-Torschaltung in voca.cpp an das Umgebungsgeräusch des eigenen
  Raums anzupassen.

---

## Plattformkompatibilität

| Betriebssystem | Status |
|---|---|
| **Linux** | Unterstützt - darauf wurde dieses Projekt gebaut und getestet. |
| **macOS** | Funktioniert wahrscheinlich, ungetestet. PortAudio und whisper.cpp unterstützen beide macOS nativ, und die Verwendung von `fork()`/`execlp()` in `voca.cpp` (siehe unten) ist POSIX und funktioniert auf macOS ebenfalls. Die einzige Sache, die still fehlschlagen würde: Der Bestätigungston beim Aufwachen/Einschlafen ruft den Linux-spezifischen Befehl `aplay` auf (siehe `playBeepBlocking()` in `voca.cpp`), den es unter macOS nicht gibt - `execlp` würde ihn nicht finden, und der Ton würde einfach nicht abgespielt (kein Absturz, derzeit keine protokollierte Fehlermeldung), alles andere würde funktionieren. Diesen einen `execlp`-Aufruf durch das in macOS eingebaute `afplay` (gleiche Argumentform) zu ersetzen, würde die Lücke schließen. Kein CUDA unter macOS (Apple hat die Unterstützung für NVIDIA-GPUs vor Jahren eingestellt) - whisper.cpp unterstützt dort stattdessen Metal-GPU-Beschleunigung, nur nicht in das `CMakeLists.txt` dieses Projekts eingebunden. |
| **Windows (nativ)** | So nicht unterstützt. `voca.cpp` verwendet für den Ton-Wiedergabemechanismus reine POSIX-APIs (`fork()`, `<unistd.h>`, `<sys/wait.h>`, `<fcntl.h>`), die es unter nativem Windows (MSVC/MinGW) nicht gibt - es kompiliert nicht, ohne diesen Mechanismus durch etwas Windows-Natives zu ersetzen (z. B. `CreateProcess` + die Windows-Multimedia-API). PortAudio und whisper.cpp selbst unterstützen Windows problemlos, es geht hier also speziell um die Ton-Implementierung, nicht um den Rest der Pipeline. |
| **Windows (WSL)** | Unterstützt - WSL ist eine echte Linux-Umgebung, also identisch zum Linux-Fall. GPU-Passthrough für CUDA ist unter WSL2 möglich, wurde von diesem Projekt aber nicht getestet. |

Das spiegelt eine bereits im gesamten `olli`-Ökosystem bestehende Annahme
wider, nichts hier neu Eingeführtes - `lira_cpp`/`tts.cpp` (die
Text-zu-Sprache-Hälfte) trifft dieselbe Entscheidung für
`fork()`/`execlp()` zu einem Kommandozeilenwerkzeug (Aufruf von
`espeak-ng`/`aplay`), sodass beide Hälften des „Ohren und Stimme"-Paars
dasselbe Linux-first-Design und denselben Portierungsweg teilen, falls das
je nötig wird.

---

## `Voca` im eigenen Code verwenden

```cpp
#include "voca.hpp"
#include <iostream>

int main() {
    Voca::Callbacks callbacks;
    callbacks.onWake  = [](const std::string& trigger) { std::cout << "woke up (" << trigger << ")\n"; };
    callbacks.onSleep = []() { std::cout << "back asleep\n"; };
    // onInterrupt feuert bei "stop talking" während der Pause - z. B. hier die eigene TTS stoppen.

    Voca person_talking("models/ggml-small.en.bin", callbacks);
    if (!person_talking.start()) return 1;   // Modell oder Mikrofon konnten nicht geladen werden

    while (true) {
        while (person_talking.textAvailable()) {
            std::string words = person_talking.getNextLine();
            std::cout << "heard: " << words << "\n";   // jeweils eine vollständige Äußerung
        }
        // ...hier kommt die restliche Arbeit der eigenen Schleife hin...
    }
}
```

Das ist die gesamte Oberfläche für den Normalfall: mit Callbacks für die
vier Ereignisse konstruieren (wake/sleep/interrupt/transcript - alle
optional, nur anschließen, was gebraucht wird), einmal `start()`
aufrufen, dann entweder auf `onTranscript` reagieren, wenn es feuert, oder
`textAvailable()`/`getNextLine()` abfragen - beide liefern denselben Text,
je nachdem, was besser zur eigenen Schleife passt. `person_talking.pause()`
aufrufen, während die eigene Sprachausgabe spricht, damit Voca sich nicht
selbst hört, `resume()` wenn sie fertig ist. Siehe die Kommentare auf
Klassenebene in `voca.hpp` für den Rest (`isRunning()`,
`wake()`/`sleep()` zum manuellen Erzwingen des Zustands usw.).

---

## Quellcodestruktur

```
source/
├── voca.hpp         Deklaration der Voca-Klasse: öffentliche API + Callbacks.
├── voca.cpp         Mikrofonaufnahme, Phrasensegmentierung per
│                    Energie-Torschaltung, whisper.cpp-Transkription und
│                    die wake/sleep/interrupt-Zustandsmaschine.
├── main.cpp          Einstiegspunkt der interaktiven Demo.
└── CMakeLists.txt    Build-Definition (voca-Bibliothek + voca_demo-
                       Executable; bezieht whisper.cpp über FetchContent,
                       bindet PortAudio ein).

models/
└── fetch-model.sh    Lädt das ggml-Modell herunter (nicht in git eingecheckt).

build/
├── cmak.sh          Kürzel: cmake -S ../source -B ../build .
└── m                Kürzel: make -j 8
```

---

## Lizenz

GNU General Public License v3.0 - siehe [LICENSE](LICENSE).
