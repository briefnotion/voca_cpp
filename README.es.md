Language: [English](README.md), [Español](README.es.md), [Français](README.fr.md), [Deutsch](README.de.md), [日本語](README.ja.md), [中文](README.zh.md), [Corporate](README.corporate.md), [Cajun](README.cajun.md), [CyberPunk](README.cyberpunk.md)

# voca_cpp

**voca_cpp** es una clase C++ pequeña y autocontenida para detección de
palabra de activación y voz a texto sin conexión - la mitad "oídos" del
asistente olli, el proyecto hermano de [`lira_cpp`](../lira_cpp) (la mitad
"voz", texto a voz).

Todo se ejecuta sin conexión: captura de micrófono vía PortAudio,
transcripción vía un [whisper.cpp](https://github.com/ggml-org/whisper.cpp)
incluido (modelo ggml, inferencia en CPU, o en GPU vía CUDA en hardware
NVIDIA - ver Compilación más abajo). Sin acceso a red en tiempo de
ejecución - solo la descarga del código fuente (vía CMake FetchContent) y
el archivo del modelo lo necesitan, ambos pasos de configuración única.

`Voca` (`source/voca.hpp`/`source/voca.cpp`) gestiona la detección de
palabra de activación, frases de reposo, una frase de interrupción
escuchada mientras está en pausa, reposo automático tras 5 minutos de
silencio, y una señal sonora - expuesto como callbacks
(`onWake`/`onSleep`/`onInterrupt`/`onTranscript`), una alternativa de
sondeo para el texto transcrito (`textAvailable()`/`getNextLine()`), y un
par `pause()`/`resume()` para que quien lo use (como el audio_control de
olli) silencie la escucha mientras su propio TTS está hablando. Una
excepción lanzada dentro de un callback se captura y se registra en lugar
de hacer caer el programa anfitrión.

---

## Compilación

### 1. Instalar dependencias

En Debian/Ubuntu:

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config portaudio19-dev libasound2-dev
```

`portaudio19-dev` trae `libasound2-dev` como dependencia en la mayoría de
las configuraciones, pero se listan ambos porque el backend ALSA de
PortAudio también lo necesita directamente. En otras distros, instala los
equivalentes (`portaudio-devel`/`alsa-lib-devel` en Fedora, etc.) con tu
gestor de paquetes.

### 2. (Opcional pero recomendado) Aceleración por GPU

whisper.cpp se ejecuta en CPU por defecto, pero la transcripción es
**dramáticamente** más rápida en una GPU NVIDIA - medido en la máquina de
desarrollo de este proyecto (CPU i5-6600 frente a una GTX 1070), los mismos
45 segundos de audio pasaron de tardar ~48s en transcribirse en CPU a ~1.1s
en GPU (una aceleración de ~43x, factor de tiempo real 1.06x -> 0.02x). Si
tienes una GPU NVIDIA, vale la pena el costo de configuración única.

Primero comprueba que tienes un controlador instalado:

```bash
nvidia-smi   # debería imprimir el nombre/versión del controlador de tu GPU, no un error
```

Si eso funciona pero `nvcc --version` falla, instala el toolkit de CUDA
(son varios GB y puede tardar varios minutos):

```bash
sudo apt update
sudo apt install -y nvidia-cuda-toolkit
nvcc --version   # confirma que ahora está disponible
```

No hay nada más que configurar - `source/CMakeLists.txt` ya activa
`GGML_CUDA=ON` incondicionalmente. Si `nvcc`/CUDA no se encuentran al
configurar, CMake simplemente compila el backend de CPU en su lugar (unos
minutos más rápido de compilar, pero lento de ejecutar) - este repositorio
no necesita saber de antemano si hay soporte de GPU disponible en la
máquina que lo compila. La compilación con CUDA en sí tarda notablemente
más que solo-CPU (~7-9 minutos frente a menos de un minuto, en esta
máquina) porque compila los kernels CUDA de ggml - ese es un costo único
por compilación limpia, no algo que pagas en cada recompilación tras tocar
`voca.cpp`.

¿Sin GPU, o con una que no es NVIDIA (AMD/Intel)? No hay nada que hacer -
compilará y se ejecutará en CPU automáticamente. whisper.cpp también tiene
backends de GPU AMD (ROCm/HIP) e Intel (SYCL) en su repositorio original,
solo que no están conectados en el `CMakeLists.txt` de este proyecto - ver
la [documentación de
whisper.cpp](https://github.com/ggml-org/whisper.cpp) si quieres añadir
uno.

**Si tienes una GPU NVIDIA distinta**, una cosa a revisar:
`CMAKE_CUDA_ARCHITECTURES` en `source/CMakeLists.txt` está actualmente fijo
en `"61"` - la capacidad de cómputo de la GTX 1070 contra la que se
compiló esto. Una tarjeta distinta (capacidad de cómputo distinta) o no
ejecutará la compilación CUDA en absoluto, o no la aprovechará
eficientemente. Busca la capacidad de cómputo de tu tarjeta (busca "\<tu
modelo de GPU\> compute capability", o revisa la [lista de
NVIDIA](https://developer.nvidia.com/cuda-gpus)) y actualiza esa línea, o
ponla como una lista de valores comunes (p. ej. `"61;75;86"`) para cubrir
más hardware en una sola compilación a costa de más tiempo de compilación.

### 3. Descargar el modelo y compilar

```bash
# Una vez: descarga el modelo ggml con el que voca_cpp transcribe.
models/fetch-model.sh

cd build
./cmak.sh   # cmake -S ../source -B ../build .
./m         # make -j 8
```

La configuración descarga el código fuente de whisper.cpp vía FetchContent
(necesita red) y, la primera vez, descarga/compila todo whisper.cpp/ggml
desde cero, incluyendo los kernels CUDA si están disponibles (ver arriba) -
todo el proceso puede tardar varios minutos en una copia limpia. Después de
eso, solo se necesita red de nuevo si borras `build/_deps` o cambias la
versión fijada de whisper.cpp en `CMakeLists.txt`; las recompilaciones
incrementales tras editar `voca.cpp` son rápidas (unos segundos), ya que
whisper.cpp/ggml no necesitan recompilarse de nuevo.

## Ejecutar la demo

```bash
build/voca_demo                       # usa models/ggml-small.en.bin por defecto
build/voca_demo /ruta/a/otro.bin      # o apunta a otro modelo ggml
```

Di una frase de activación ("hey voca" - whisper suele escuchar mal esta
palabra inventada, así que la detección de activación acepta cualquier
palabra que empiece por "vo" justo después de "hey", lo cual cubre las
malas interpretaciones observadas en las pruebas: voka, volca, volka,
volker, vopa, vodka, volco, y cualquier "voca"/"voka" suelto), luego habla
con normalidad; di una frase de reposo ("sleep voca" o "stop listening")
para volver a dormir.

También acepta algunos comandos (escribe y pulsa Enter): `p` alterna
"ocupado" para simular que el TTS está hablando, para probar la frase de
interrupción ("stop talking") sin necesitar olli de por medio; `w`/`s`
fuerzan despertar/dormir directamente; Enter solo muestra el estado actual;
`q` sale (Ctrl-C también funciona).

Variables de entorno útiles (principalmente para ajustar en una máquina
nueva):
- `VOCA_INPUT_DEVICE=<índice>` - fija un dispositivo de entrada de
  PortAudio específico en lugar de depender del "default" de
  ALSA/pipewire del sistema (que no siempre es el micrófono que esperas -
  ejecuta el listado de dispositivos con cualquier herramienta de
  PortAudio para encontrar los índices).
- `VOCA_DEBUG=1` - imprime niveles de energía del micrófono y eventos de
  frase/transcripción por stderr, para ajustar los umbrales de la
  compuerta de energía en voca.cpp según el ruido ambiente de tu
  habitación.

---

## Compatibilidad de plataformas

| SO | Estado |
|---|---|
| **Linux** | Compatible - en lo que este proyecto se construyó y probó. |
| **macOS** | Probablemente funciona, sin probar. PortAudio y whisper.cpp soportan macOS nativamente, y el uso de `fork()`/`execlp()` en `voca.cpp` (ver abajo) es POSIX y también funciona bien en macOS. Lo único que fallaría en silencio: la señal sonora de confirmación de activación/reposo invoca el comando `aplay`, específico de Linux (ver `playBeepBlocking()` en `voca.cpp`), que no existe en macOS - `execlp` no lo encontraría y el sonido simplemente no se reproduciría (sin caída, sin error registrado actualmente), todo lo demás funcionaría. Cambiar esa llamada a `execlp` por `afplay`, incluido en macOS (misma forma de argumentos), cerraría esa brecha. No hay CUDA en macOS (Apple dejó de dar soporte a GPUs NVIDIA hace años) - whisper.cpp soporta aceleración por GPU con Metal ahí en su lugar, solo que no está conectada en el `CMakeLists.txt` de este proyecto. |
| **Windows (nativo)** | No compatible tal cual. `voca.cpp` usa APIs exclusivas de POSIX (`fork()`, `<unistd.h>`, `<sys/wait.h>`, `<fcntl.h>`) para el mecanismo de reproducción del sonido, que no existen en Windows nativo (MSVC/MinGW) - no compilará sin reemplazar ese mecanismo por algo nativo de Windows (p. ej. `CreateProcess` + la API multimedia de Windows). PortAudio y whisper.cpp en sí funcionan bien en Windows, así que esto es específicamente sobre la implementación del sonido, no sobre el resto de la canalización. |
| **Windows (WSL)** | Compatible - WSL es un entorno Linux real, así que es igual que el caso de Linux. El paso de GPU para CUDA es posible bajo WSL2 pero no es algo que este proyecto haya probado. |

Esto refleja la suposición ya existente en todo el ecosistema `olli`, no
algo nuevo introducido aquí - `lira_cpp`/`tts.cpp` (la mitad de texto a
voz) hace la misma elección de `fork()`/`execlp()` hacia una herramienta de
línea de comandos (invocando `espeak-ng`/`aplay`), así que ambas mitades
del par "oídos y voz" comparten el mismo diseño centrado en Linux y la
misma ruta de portabilidad si alguna vez hiciera falta.

---

## Usar `Voca` en tu propio código

```cpp
#include "voca.hpp"
#include <iostream>

int main() {
    Voca::Callbacks callbacks;
    callbacks.onWake  = [](const std::string& trigger) { std::cout << "woke up (" << trigger << ")\n"; };
    callbacks.onSleep = []() { std::cout << "back asleep\n"; };
    // onInterrupt se dispara con "stop talking" mientras está en pausa - p. ej. detén ahí tu TTS.

    Voca person_talking("models/ggml-small.en.bin", callbacks);
    if (!person_talking.start()) return 1;   // el modelo o el micrófono no se pudieron cargar

    while (true) {
        while (person_talking.textAvailable()) {
            std::string words = person_talking.getNextLine();
            std::cout << "heard: " << words << "\n";   // una locución completa a la vez
        }
        // ...aquí va el resto del trabajo de tu propio bucle...
    }
}
```

Esa es toda la superficie para el caso común: construir con callbacks para
los cuatro eventos (wake/sleep/interrupt/transcript - todos opcionales,
conecta solo los que necesites), llamar a `start()` una vez, y luego o
reaccionar a `onTranscript` cuando se dispara, o sondear
`textAvailable()`/`getNextLine()` - ambos entregan el mismo texto, elige
el que mejor encaje en tu bucle. Llama a `person_talking.pause()` mientras
tu propio TTS está hablando para que Voca no se escuche a sí mismo, y
`resume()` cuando termine. Consulta los comentarios a nivel de clase en
`voca.hpp` para el resto (`isRunning()`, `wake()`/`sleep()` para forzar el
estado manualmente, etc.).

---

## Estructura del código fuente

```
source/
├── voca.hpp         Declaración de la clase Voca: API pública + callbacks.
├── voca.cpp         Captura de micrófono, segmentación de frases por
│                    compuerta de energía, transcripción con whisper.cpp,
│                    y la máquina de estados wake/sleep/interrupt.
├── main.cpp          Punto de entrada de la demo interactiva.
└── CMakeLists.txt    Definición de compilación (biblioteca voca + ejecutable
                       voca_demo; incluye whisper.cpp vía FetchContent, enlaza PortAudio).

models/
└── fetch-model.sh    Descarga el modelo ggml (no incluido en git).

build/
├── cmak.sh          Atajo: cmake -S ../source -B ../build .
└── m                Atajo: make -j 8
```

---

## Licencia

GNU General Public License v3.0 - ver [LICENSE](LICENSE).
