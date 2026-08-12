#!/usr/bin/env bash
# Downloads the ggml-format Whisper model voca_cpp uses for offline
# speech-to-text. Only this script needs network access - once the file is
# here, Voca never talks to the network at runtime.
set -euo pipefail
cd "$(dirname "$0")"
curl -L --progress-bar -o ggml-small.en.bin \
    https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.en.bin
