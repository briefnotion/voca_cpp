Language: [English](README.md), [Español](README.es.md), [Français](README.fr.md), [Deutsch](README.de.md), [日本語](README.ja.md), [中文](README.zh.md), [Corporate](README.corporate.md), [Cajun](README.cajun.md), [CyberPunk](README.cyberpunk.md)

# voca_cpp

**voca_cpp** est une petite classe C++ autonome pour la détection de mot de
réveil et la reconnaissance vocale hors ligne - la moitié « oreilles » de
l'assistant olli, le projet frère de [`lira_cpp`](../lira_cpp) (la moitié
« voix », synthèse vocale).

Tout fonctionne hors ligne : capture du micro via PortAudio, transcription
via un [whisper.cpp](https://github.com/ggml-org/whisper.cpp) embarqué
(modèle ggml, inférence CPU, ou GPU via CUDA sur matériel NVIDIA - voir
Compilation ci-dessous). Aucun accès réseau à l'exécution - seuls le
téléchargement des sources (via CMake FetchContent) et le fichier du
modèle en ont besoin, deux étapes de configuration ponctuelles.

`Voca` (`source/voca.hpp`/`source/voca.cpp`) gère la détection du mot de
réveil, les phrases de mise en veille, une phrase d'interruption entendue
en pause, la mise en veille automatique après 5 minutes de silence, et un
bip sonore - exposés sous forme de callbacks
(`onWake`/`onSleep`/`onInterrupt`/`onTranscript`), une alternative par
sondage pour le texte transcrit (`textAvailable()`/`getNextLine()`), et une
paire `pause()`/`resume()` permettant à l'appelant (comme l'audio_control
d'olli) de couper l'écoute pendant que sa propre synthèse vocale parle. Une
exception levée dans un callback est capturée et journalisée plutôt que de
faire planter le programme hôte.

---

## Compilation

### 1. Installer les dépendances

Sur Debian/Ubuntu :

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config portaudio19-dev libasound2-dev
```

`portaudio19-dev` entraîne `libasound2-dev` comme dépendance sur la plupart
des configurations, mais les deux sont listés car le backend ALSA de
PortAudio en a aussi besoin directement. Sur d'autres distributions,
installez les équivalents (`portaudio-devel`/`alsa-lib-devel` sur Fedora,
etc.) avec votre gestionnaire de paquets.

### 2. (Optionnel mais recommandé) Accélération GPU

whisper.cpp tourne sur CPU par défaut, mais la transcription est
**nettement** plus rapide sur un GPU NVIDIA - mesuré sur la machine de
développement de ce projet (CPU i5-6600 contre une GTX 1070), les mêmes 45
secondes d'audio sont passées de ~48s à transcrire sur CPU à ~1,1s sur GPU
(un gain d'environ 43x, facteur temps réel 1,06x -> 0,02x). Si vous avez un
GPU NVIDIA, ça vaut le coût de configuration ponctuel.

Vérifiez d'abord qu'un pilote est installé :

```bash
nvidia-smi   # devrait afficher le nom/la version du pilote de votre GPU, pas une erreur
```

Si ça fonctionne mais que `nvcc --version` échoue, installez le toolkit
CUDA (quelques Go, plusieurs minutes) :

```bash
sudo apt update
sudo apt install -y nvidia-cuda-toolkit
nvcc --version   # confirme qu'il est maintenant disponible
```

Rien d'autre à configurer - `source/CMakeLists.txt` active déjà
`GGML_CUDA=ON` inconditionnellement. Si `nvcc`/CUDA ne sont pas trouvés à
la configuration, CMake compile simplement le backend CPU à la place
(quelques minutes plus rapide à compiler, mais lent à l'exécution) - ce
dépôt n'a pas besoin de savoir à l'avance si le support GPU est disponible
sur la machine qui le compile. La compilation CUDA elle-même prend
nettement plus de temps que le CPU seul (~7-9 minutes contre moins d'une
minute, sur cette machine) car elle compile les noyaux CUDA de ggml -
c'est un coût ponctuel par compilation propre, pas quelque chose que vous
payez à chaque recompilation après avoir touché `voca.cpp`.

Pas de GPU, ou un GPU non-NVIDIA (AMD/Intel) ? Rien à faire - ça compilera
et tournera sur CPU automatiquement. whisper.cpp dispose aussi de backends
GPU AMD (ROCm/HIP) et Intel (SYCL) en amont, simplement pas branchés dans
le `CMakeLists.txt` de ce projet - voir la [documentation de
whisper.cpp](https://github.com/ggml-org/whisper.cpp) si vous voulez en
ajouter un.

**Si vous avez un GPU NVIDIA différent**, une chose à vérifier :
`CMAKE_CUDA_ARCHITECTURES` dans `source/CMakeLists.txt` est actuellement
fixé à `"61"` - la capacité de calcul de la GTX 1070 utilisée pour cette
compilation. Une carte différente (capacité de calcul différente) soit ne
lancera pas du tout la compilation CUDA, soit ne l'utilisera pas
efficacement. Trouvez la capacité de calcul de votre carte (cherchez
« \<votre modèle de GPU\> compute capability », ou consultez la [liste de
NVIDIA](https://developer.nvidia.com/cuda-gpus)) et mettez à jour cette
ligne, ou fixez-la à une liste de valeurs courantes (p. ex. `"61;75;86"`)
pour couvrir plus de matériel en une seule compilation, au prix d'un temps
de compilation plus long.

### 3. Récupérer le modèle et compiler

```bash
# Une seule fois : récupère le modèle ggml avec lequel voca_cpp transcrit.
models/fetch-model.sh

cd build
./cmak.sh   # cmake -S ../source -B ../build .
./m         # make -j 8
```

La configuration récupère les sources de whisper.cpp via FetchContent
(nécessite le réseau) et, la première fois, télécharge/compile tout
whisper.cpp/ggml depuis zéro, y compris les noyaux CUDA si disponibles
(voir ci-dessus) - le tout peut prendre plusieurs minutes sur une copie
propre. Ensuite, le réseau n'est de nouveau nécessaire que si vous
supprimez `build/_deps` ou changez la version figée de whisper.cpp dans
`CMakeLists.txt` ; les recompilations incrémentales après modification de
`voca.cpp` sont rapides (quelques secondes), car whisper.cpp/ggml n'ont pas
besoin d'être recompilés.

## Lancer la démo

```bash
build/voca_demo                       # utilise models/ggml-small.en.bin par défaut
build/voca_demo /chemin/vers/autre.bin  # ou pointe vers un autre modèle ggml
```

Dites une phrase de réveil (« hey voca » - whisper comprend souvent mal ce
mot inventé, donc la détection accepte tout mot commençant par « vo »
juste après « hey », ce qui couvre les mésinterprétations observées en
test : voka, volca, volka, volker, vopa, vodka, volco, et tout « voca »/
« voka » isolé), puis parlez normalement ; dites une phrase de mise en
veille (« sleep voca » ou « stop listening ») pour se rendormir.

Accepte aussi quelques commandes (à taper puis Entrée) : `p` bascule
« occupé » pour simuler que la synthèse vocale parle, afin de tester la
phrase d'interruption (« stop talking ») sans avoir besoin d'olli ; `w`/`s`
forcent directement le réveil/la mise en veille ; Entrée seule affiche
l'état actuel ; `q` quitte (Ctrl-C fonctionne aussi).

Variables d'environnement utiles (surtout pour ajuster sur une nouvelle
machine) :
- `VOCA_INPUT_DEVICE=<index>` - fixe un périphérique d'entrée PortAudio
  précis plutôt que de dépendre du « default » ALSA/pipewire du système
  (qui n'est pas toujours le micro attendu - utilisez n'importe quel outil
  PortAudio pour lister les indices des périphériques).
- `VOCA_DEBUG=1` - affiche les niveaux d'énergie du micro et les
  événements de phrase/transcription sur stderr, pour ajuster les seuils
  de la porte d'énergie dans voca.cpp selon le bruit ambiant de votre
  pièce.

---

## Compatibilité des plateformes

| OS | Statut |
|---|---|
| **Linux** | Pris en charge - c'est sur cette plateforme que le projet est construit et testé. |
| **macOS** | Fonctionne probablement, non testé. PortAudio et whisper.cpp prennent tous deux en charge macOS nativement, et l'usage de `fork()`/`execlp()` dans `voca.cpp` (voir ci-dessous) est POSIX et fonctionne aussi bien sur macOS. La seule chose qui échouerait silencieusement : le bip de confirmation de réveil/veille appelle la commande `aplay`, spécifique à Linux (voir `playBeepBlocking()` dans `voca.cpp`), qui n'existe pas sur macOS - `execlp` ne la trouverait pas et le bip ne jouerait simplement pas (pas de plantage, pas d'erreur journalisée actuellement), tout le reste fonctionnerait. Remplacer cet appel `execlp` par `afplay`, intégré à macOS (même forme d'arguments), comblerait l'écart. Pas de CUDA sur macOS (Apple a abandonné le support des GPU NVIDIA il y a des années) - whisper.cpp prend en charge l'accélération GPU Metal là-bas à la place, simplement pas branchée dans le `CMakeLists.txt` de ce projet. |
| **Windows (natif)** | Non pris en charge tel quel. `voca.cpp` utilise des API strictement POSIX (`fork()`, `<unistd.h>`, `<sys/wait.h>`, `<fcntl.h>`) pour le mécanisme de lecture du bip, qui n'existent pas sur Windows natif (MSVC/MinGW) - ça ne compilera pas sans remplacer ce mécanisme par quelque chose de natif Windows (p. ex. `CreateProcess` + l'API multimédia Windows). PortAudio et whisper.cpp eux-mêmes prennent bien en charge Windows, donc c'est spécifiquement une question d'implémentation du bip, pas du reste du pipeline. |
| **Windows (WSL)** | Pris en charge - WSL est un véritable environnement Linux, donc c'est identique au cas Linux. Le passage du GPU pour CUDA est possible sous WSL2 mais n'a pas été testé par ce projet. |

Ceci reflète une hypothèse déjà présente dans tout l'écosystème `olli`, pas
quelque chose de nouveau introduit ici - `lira_cpp`/`tts.cpp` (la moitié
synthèse vocale) fait le même choix `fork()`/`execlp()` vers un outil en
ligne de commande (en appelant `espeak-ng`/`aplay`), donc les deux moitiés
de la paire « oreilles et voix » partagent la même conception centrée sur
Linux et le même chemin de portage si jamais nécessaire.

---

## Utiliser `Voca` dans votre propre code

```cpp
#include "voca.hpp"
#include <iostream>

int main() {
    Voca::Callbacks callbacks;
    callbacks.onWake  = [](const std::string& trigger) { std::cout << "woke up (" << trigger << ")\n"; };
    callbacks.onSleep = []() { std::cout << "back asleep\n"; };
    // onInterrupt se déclenche sur "stop talking" en pause - p. ex. arrêtez votre TTS ici.

    Voca person_talking("models/ggml-small.en.bin", callbacks);
    if (!person_talking.start()) return 1;   // échec du chargement du modèle ou du micro

    while (true) {
        while (person_talking.textAvailable()) {
            std::string words = person_talking.getNextLine();
            std::cout << "heard: " << words << "\n";   // un énoncé complet à la fois
        }
        // ...le reste du travail de votre propre boucle va ici...
    }
}
```

C'est toute la surface pour le cas courant : construire avec des callbacks
pour les quatre événements (wake/sleep/interrupt/transcript - tous
optionnels, ne branchez que ce dont vous avez besoin), appeler `start()`
une fois, puis soit réagir à `onTranscript` quand il se déclenche, soit
sonder `textAvailable()`/`getNextLine()` - les deux livrent le même texte,
choisissez ce qui convient à votre boucle. Appelez
`person_talking.pause()` pendant que votre propre TTS parle pour que Voca
ne s'entende pas lui-même, `resume()` une fois terminé. Voir les
commentaires au niveau de la classe dans `voca.hpp` pour le reste
(`isRunning()`, `wake()`/`sleep()` pour forcer l'état manuellement, etc.).

---

## Organisation du code source

```
source/
├── voca.hpp         Déclaration de la classe Voca : API publique + callbacks.
├── voca.cpp         Capture micro, segmentation de phrases par porte
│                    d'énergie, transcription whisper.cpp, et la machine
│                    à états wake/sleep/interrupt.
├── main.cpp          Point d'entrée de la démo interactive.
└── CMakeLists.txt    Définition de compilation (bibliothèque voca +
                       exécutable voca_demo ; récupère whisper.cpp via
                       FetchContent, lie PortAudio).

models/
└── fetch-model.sh    Télécharge le modèle ggml (non versionné dans git).

build/
├── cmak.sh          Raccourci : cmake -S ../source -B ../build .
└── m                Raccourci : make -j 8
```

---

## Licence

GNU General Public License v3.0 - voir [LICENSE](LICENSE).
