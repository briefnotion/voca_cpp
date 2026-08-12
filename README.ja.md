Language: [English](README.md), [Español](README.es.md), [Français](README.fr.md), [Deutsch](README.de.md), [日本語](README.ja.md), [中文](README.zh.md), [Corporate](README.corporate.md), [Cajun](README.cajun.md), [CyberPunk](README.cyberpunk.md)

# voca_cpp

**voca_cpp** は、オフラインのウェイクワード検出と音声認識を行う、小さく
自己完結した C++ クラスです - olli アシスタントの「耳」の部分にあたり、
[`lira_cpp`](../lira_cpp)(「声」の部分、音声合成)の姉妹プロジェクトです。

すべてオフラインで動作します: PortAudio によるマイク入力、同梱の
[whisper.cpp](https://github.com/ggml-org/whisper.cpp)(ggml モデル、CPU
推論、または NVIDIA ハードウェア上での CUDA による GPU 推論 - 下記の
「ビルド」を参照)による文字起こし。実行時にネットワークアクセスは不要
です - ソースの取得(CMake FetchContent 経由)とモデルファイルの取得の
みネットワークが必要で、どちらも一度きりのセットアップです。

`Voca`(`source/voca.hpp`/`source/voca.cpp`)は、ウェイクワード検出、
スリープフレーズ、一時停止中に聞き取る割り込みフレーズ、5分間の無音後
の自動スリープ、そしてビープ音のフィードバックを扱います - これらは
コールバック(`onWake`/`onSleep`/`onInterrupt`/`onTranscript`)、文字起こし
テキスト用のポーリング方式の代替手段(`textAvailable()`/
`getNextLine()`)、そして呼び出し元(olli の audio_control など)が自身
の音声合成が話している間だけ聞き取りをミュートするための
`pause()`/`resume()` のペアとして公開されています。コールバック内で
投げられた例外は捕捉され、ログに記録されるだけで、ホストプログラムを
クラッシュさせることはありません。

---

## ビルド

### 1. 依存関係のインストール

Debian/Ubuntu の場合:

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config portaudio19-dev libasound2-dev
```

ほとんどの環境では `portaudio19-dev` が依存関係として `libasound2-dev`
を引き込みますが、PortAudio の ALSA バックエンドが直接必要とすることも
あるため両方を挙げています。他のディストリビューションでは、パッケージ
マネージャで同等のもの(Fedora なら `portaudio-devel`/`alsa-lib-devel`
など)をインストールしてください。

### 2. (任意ですが推奨)GPU アクセラレーション

whisper.cpp はデフォルトで CPU 上で動作しますが、NVIDIA GPU 上での文字
起こしは**劇的に**高速です - このプロジェクトの開発機(i5-6600 CPU と
GTX 1070 の比較)で計測したところ、同じ45秒の音声の文字起こしに CPU で
約48秒かかっていたものが GPU では約1.1秒になりました(約43倍の高速化、
リアルタイム係数は 1.06x から 0.02x へ)。NVIDIA GPU をお持ちなら、一度
だけのセットアップコストをかける価値があります。

まずドライバがインストールされているか確認してください:

```bash
nvidia-smi   # エラーではなく GPU 名/ドライババージョンが表示されるはず
```

これが動作するのに `nvcc --version` が失敗する場合は、CUDA ツールキット
をインストールしてください(数 GB あり、数分かかることがあります):

```bash
sudo apt update
sudo apt install -y nvidia-cuda-toolkit
nvcc --version   # 利用可能になったことを確認
```

他に設定することはありません - `source/CMakeLists.txt` はすでに無条件
に `GGML_CUDA=ON` を設定しています。構成時に `nvcc`/CUDA が見つからな
い場合、CMake は代わりに CPU バックエンドをビルドするだけです(ビルド
は数分速くなりますが、実行は遅くなります) - このリポジトリは、ビルド
するマシンに GPU サポートがあるかどうかを事前に知る必要がありません。
CUDA のビルド自体は CPU のみの場合より明らかに時間がかかります(この
マシンでは約7〜9分 vs 1分未満)。これは ggml の CUDA カーネルをコンパ
イルするためで、クリーンビルドごとに一度だけかかるコストであり、
`voca.cpp` を編集するたびのリビルドで毎回かかるものではありません。

GPU がない、または NVIDIA 以外(AMD/Intel)の場合はどうすればよいで
しょうか? 何もする必要はありません - 自動的に CPU のみでビルド・実行
されます。whisper.cpp の本家には AMD(ROCm/HIP)と Intel(SYCL)の GPU
バックエンドもありますが、このプロジェクトの `CMakeLists.txt` には組み
込まれていません - 追加したい場合は [whisper.cpp 本家のドキュメント]
(https://github.com/ggml-org/whisper.cpp) を参照してください。

**別の NVIDIA GPU をお持ちの場合**、確認すべき点が一つあります:
`source/CMakeLists.txt` の `CMAKE_CUDA_ARCHITECTURES` は現在 `"61"` に
固定されています - これはこのビルドで使用した GTX 1070 の Compute
Capability です。異なるカード(異なる Compute Capability)では、CUDA
ビルドがまったく動作しないか、効率的に使用されません。お使いのカードの
Compute Capability を調べ(「\<GPU モデル名\> compute capability」で検索
するか、[NVIDIA のリスト](https://developer.nvidia.com/cuda-gpus) を
確認)、その行を更新するか、複数の一般的な値のリストに設定してください
(例: `"61;75;86"`)。これによりコンパイル時間は延びますが、一度のビル
ドでより多くのハードウェアに対応できます。

### 3. モデルの取得とビルド

```bash
# 一度だけ: voca_cpp が文字起こしに使う ggml モデルを取得します。
models/fetch-model.sh

cd build
./cmak.sh   # cmake -S ../source -B ../build .
./m         # make -j 8
```

構成時に FetchContent 経由で whisper.cpp のソースを取得します(ネット
ワークが必要)。初回は whisper.cpp/ggml 全体をゼロからダウンロード・
コンパイルし、利用可能であれば CUDA カーネルも含めます(上記参照) -
クリーンなチェックアウトでは全体で数分かかることがあります。その後、
`build/_deps` を削除するか `CMakeLists.txt` の whisper.cpp の固定バー
ジョンを変更しない限り、ネットワークは再び必要ありません。`voca.cpp`
自体を編集した後の増分ビルドは高速です(数秒程度)。whisper.cpp/ggml
を再コンパイルする必要がないためです。

## デモの実行

```bash
build/voca_demo                       # デフォルトで models/ggml-small.en.bin を使用
build/voca_demo /path/to/other.bin    # または別の ggml モデルを指定
```

ウェイクフレーズを言ってください(「hey voca」 - whisper はこの造語を
よく聞き間違えるため、ウェイクワード検出は「hey」の直後に「vo」で始まる
任意の単語を受け入れます。これはテストで観測された聞き間違いをカバーし
ます: voka、volca、volka、volker、vopa、vodka、volco、および単独の
「voca」/「voka」)。その後は通常どおり話してください。スリープフレーズ
(「sleep voca」または「stop listening」)を言うと再びスリープ状態に
戻ります。

いくつかのコマンドも受け付けます(入力して Enter): `p` で「busy」状態
を切り替え、音声合成が話している状態をシミュレートして、olli を介さず
に割り込みフレーズ(「stop talking」)をテストできます; `w`/`s` で
直接ウェイク/スリープを強制します; Enter のみで現在の状態を表示します;
`q` で終了します(Ctrl-C も使えます)。

便利な環境変数(主に新しいマシンでの調整用):
- `VOCA_INPUT_DEVICE=<インデックス>` - システムの ALSA/pipewire の
  「default」(期待するマイクとは限りません)に頼るのではなく、特定の
  PortAudio 入力デバイスを固定します - インデックスを調べるには任意の
  PortAudio ツールでデバイス一覧を実行してください。
- `VOCA_DEBUG=1` - マイクのエネルギーレベルとフレーズ/文字起こしイベン
  トを stderr に出力します。voca.cpp のエネルギーゲートの閾値を、自分
  の部屋の環境音に合わせて調整するのに使います。

---

## プラットフォーム互換性

| OS | ステータス |
|---|---|
| **Linux** | サポート対象 - このプロジェクトはこの環境でビルド・テストされています。 |
| **macOS** | 動作する可能性は高いですが未検証です。PortAudio と whisper.cpp はどちらもネイティブに macOS をサポートしており、`voca.cpp` の `fork()`/`execlp()` の使用(下記参照)も POSIX なので macOS でも問題なく動作します。唯一静かに機能しなくなる点: ウェイク/スリープの確認ビープ音は Linux 固有の `aplay` コマンドを呼び出しますが(`voca.cpp` の `playBeepBlocking()` を参照)、macOS には存在しません - `execlp` はそれを見つけられず、ビープ音は単に再生されません(クラッシュはせず、現状ではエラーログも出ません)。それ以外はすべて動作します。その `execlp` の呼び出しを macOS 標準の `afplay`(引数の形式は同じ)に置き換えれば、この差は埋まります。macOS では CUDA が使えません(Apple は何年も前に NVIDIA GPU のサポートを廃止しました) - whisper.cpp は代わりに Metal による GPU アクセラレーションをサポートしていますが、このプロジェクトの `CMakeLists.txt` には組み込まれていません。 |
| **Windows(ネイティブ)** | 現状ではサポートされていません。`voca.cpp` はビープ音再生の仕組みに POSIX 専用の API(`fork()`、`<unistd.h>`、`<sys/wait.h>`、`<fcntl.h>`)を使用しており、これらはネイティブの Windows(MSVC/MinGW)には存在しません - この仕組みを Windows ネイティブな何か(例えば `CreateProcess` と Windows マルチメディア API)に置き換えない限りコンパイルできません。PortAudio と whisper.cpp 自体は Windows を問題なくサポートしているため、これは特にビープ音の実装に関する話であり、パイプライン全体の話ではありません。 |
| **Windows(WSL)** | サポート対象 - WSL は本物の Linux 環境なので、Linux の場合と同じです。WSL2 では CUDA 用の GPU パススルーが可能ですが、このプロジェクトではテストされていません。 |

これは `olli` エコシステム全体に既にある前提を反映したもので、ここで
新しく導入されたものではありません - `lira_cpp`/`tts.cpp`(音声合成の
半分)も同じように `fork()`/`execlp()` でコマンドラインツールを呼び出す
選択をしています(`espeak-ng`/`aplay` の呼び出し)。そのため「耳と声」
のペアの両半分は同じ Linux ファーストの設計と、必要になった場合の同じ
移植経路を共有しています。

---

## 自分のコードで `Voca` を使う

```cpp
#include "voca.hpp"
#include <iostream>

int main() {
    Voca::Callbacks callbacks;
    callbacks.onWake  = [](const std::string& trigger) { std::cout << "woke up (" << trigger << ")\n"; };
    callbacks.onSleep = []() { std::cout << "back asleep\n"; };
    // onInterrupt は一時停止中に "stop talking" で発火します - 例えばここで自分の音声合成を止めます。

    Voca person_talking("models/ggml-small.en.bin", callbacks);
    if (!person_talking.start()) return 1;   // モデルまたはマイクの読み込みに失敗

    while (true) {
        while (person_talking.textAvailable()) {
            std::string words = person_talking.getNextLine();
            std::cout << "heard: " << words << "\n";   // 一度に完全な発話を一つずつ
        }
        // ...ここに自分のループの他の処理を書く...
    }
}
```

一般的な用途で必要なのはこれだけです: 4つのイベント
(wake/sleep/interrupt/transcript - すべて任意で、必要なものだけ配線
すればよい)用のコールバックを渡して構築し、一度 `start()` を呼び、
あとは発火する `onTranscript` に反応するか、`textAvailable()`/
`getNextLine()` をポーリングするか、どちらでも同じテキストが得られる
ので自分のループに合う方を選んでください。自分の音声合成が話している
間は `person_talking.pause()` を呼んで Voca が自分自身の声を聞かない
ようにし、終わったら `resume()` を呼んでください。その他については
`voca.hpp` のクラスレベルのコメントを参照してください(`isRunning()`、
状態を手動で強制する `wake()`/`sleep()` など)。

---

## ソースの構成

```
source/
├── voca.hpp         Voca クラスの宣言: 公開 API + コールバック。
├── voca.cpp         マイク入力、エネルギーゲートによるフレーズ分割、
│                    whisper.cpp による文字起こし、および
│                    wake/sleep/interrupt の状態機械。
├── main.cpp          インタラクティブなデモのエントリポイント。
└── CMakeLists.txt    ビルド定義(voca ライブラリ + voca_demo 実行ファイル;
                       FetchContent 経由で whisper.cpp を取得し、
                       PortAudio をリンク)。

models/
└── fetch-model.sh    ggml モデルをダウンロードします(git には含まれません)。

build/
├── cmak.sh          ショートカット: cmake -S ../source -B ../build .
└── m                ショートカット: make -j 8
```

---

## ライセンス

GNU General Public License v3.0 - [LICENSE](LICENSE) を参照してください。
