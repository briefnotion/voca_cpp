Language: [English](README.md), [Español](README.es.md), [Français](README.fr.md), [Deutsch](README.de.md), [日本語](README.ja.md), [中文](README.zh.md), [Corporate](README.corporate.md), [Cajun](README.cajun.md), [CyberPunk](README.cyberpunk.md)

# voca_cpp

**voca_cpp** 是一个小巧、自包含的 C++ 类,用于离线唤醒词检测和语音转
文字 —— 是 olli 助手的"耳朵"部分,与 [`lira_cpp`](../lira_cpp)
(负责"声音"部分,文字转语音)是姊妹项目。

一切都离线运行:通过 PortAudio 采集麦克风音频,通过内置的
[whisper.cpp](https://github.com/ggml-org/whisper.cpp) 进行转录(ggml
模型,CPU 推理,或在 NVIDIA 硬件上通过 CUDA 使用 GPU —— 详见下方的
"编译"部分)。运行时不需要联网 —— 只有获取源代码(通过 CMake
FetchContent)和模型文件这两个一次性的设置步骤需要联网。

`Voca`(`source/voca.hpp`/`source/voca.cpp`)负责处理唤醒词检测、
休眠短语、暂停期间监听的打断短语、5 分钟静默后自动休眠,以及提示音
反馈 —— 这些都通过回调
(`onWake`/`onSleep`/`onInterrupt`/`onTranscript`)公开,还提供了一个
轮询方式的转录文本替代接口(`textAvailable()`/`getNextLine()`),以及
一对 `pause()`/`resume()`,供调用方(比如 olli 的 audio_control)在自身
的语音合成正在播放时静音监听。回调函数内抛出的异常会被捕获并记录日志,
而不会导致宿主程序崩溃。

---

## 编译

### 1. 安装依赖

在 Debian/Ubuntu 上:

```bash
sudo apt update
sudo apt install -y build-essential cmake git pkg-config portaudio19-dev libasound2-dev
```

在大多数配置中,`portaudio19-dev` 会自动引入 `libasound2-dev` 作为
依赖,但这里两者都列出来了,因为 PortAudio 的 ALSA 后端也会直接用到它。
在其他发行版上,用对应的包管理器安装等效的包(例如 Fedora 上的
`portaudio-devel`/`alsa-lib-devel`)。

### 2. (可选但推荐)GPU 加速

whisper.cpp 默认在 CPU 上运行,但在 NVIDIA GPU 上转录速度会**显著**
提升 —— 在本项目的开发机(i5-6600 CPU 对比 GTX 1070)上测得,同样 45
秒的音频,CPU 转录耗时约 48 秒,GPU 只需约 1.1 秒(约 43 倍加速,
实时因子从 1.06x 降到 0.02x)。如果你有 NVIDIA GPU,这一次性的设置
成本是值得的。

先确认已安装驱动:

```bash
nvidia-smi   # 应该打印出你的 GPU 名称/驱动版本,而不是报错
```

如果这一步成功但 `nvcc --version` 失败,就安装 CUDA 工具包(大约几
GB,可能需要几分钟):

```bash
sudo apt update
sudo apt install -y nvidia-cuda-toolkit
nvcc --version   # 确认现在可用了
```

没有其他需要配置的 —— `source/CMakeLists.txt` 已经无条件设置了
`GGML_CUDA=ON`。如果在配置阶段找不到 `nvcc`/CUDA,CMake 会直接改为
构建 CPU 后端(编译快几分钟,但运行慢)——本仓库不需要提前知道构建
它的机器是否支持 GPU。CUDA 构建本身比纯 CPU 构建明显耗时更长(在这台
机器上约 7-9 分钟,对比不到一分钟),因为需要编译 ggml 的 CUDA 内核 ——
这是每次干净构建才需要付出的一次性成本,而不是每次修改 `voca.cpp` 后
重新构建都要承担的开销。

没有 GPU,或者是非 NVIDIA 的 GPU(AMD/Intel)?什么都不用做 —— 会自动
以纯 CPU 方式构建和运行。whisper.cpp 上游还有 AMD(ROCm/HIP)和
Intel(SYCL)的 GPU 后端,只是本项目的 `CMakeLists.txt` 没有接入 ——
如果想添加,请参阅 [whisper.cpp 官方文档](https://github.com/ggml-org/whisper.cpp)。

**如果你用的是另一款 NVIDIA GPU**,有一点需要检查:
`source/CMakeLists.txt` 中的 `CMAKE_CUDA_ARCHITECTURES` 目前硬编码为
`"61"` —— 这是构建本项目所用的 GTX 1070 的计算能力(compute
capability)。不同的显卡(不同的计算能力)要么完全无法运行 CUDA 构建,
要么无法高效使用它。查一下你的显卡的计算能力(搜索"\<你的 GPU 型号\>
compute capability",或查看 [NVIDIA 的列表](https://developer.nvidia.com/cuda-gpus)),
然后更新那一行,或者将其设为一组常见值的列表(例如
`"61;75;86"`),以便一次构建覆盖更多硬件,代价是编译时间更长。

### 3. 获取模型并编译

```bash
# 一次性操作:获取 voca_cpp 用来转录的 ggml 模型。
models/fetch-model.sh

cd build
./cmak.sh   # cmake -S ../source -B ../build .
./m         # make -j 8
```

配置阶段会通过 FetchContent 拉取 whisper.cpp 源码(需要联网),首次
构建会从零下载/编译整个 whisper.cpp/ggml,如果可用还会包含 CUDA 内核
(见上文)——在全新检出的情况下整个过程可能需要几分钟。之后,只有在
删除 `build/_deps` 或修改 `CMakeLists.txt` 中固定的 whisper.cpp 版本
时才会再次需要联网;之后修改 `voca.cpp` 本身的增量重新构建会很快
(几秒钟),因为 whisper.cpp/ggml 不需要重新编译。

## 运行 demo

```bash
build/voca_demo                       # 默认使用 models/ggml-small.en.bin
build/voca_demo /path/to/other.bin    # 或指定其他 ggml 模型
```

说一句唤醒词("hey voca" —— whisper 经常听错这个生造词,因此唤醒检测
会接受紧跟在 "hey" 后面、任何以 "vo" 开头的词,这涵盖了测试中观察到
的各种听错结果:voka、volca、volka、volker、vopa、vodka、volco,以及
单独出现的 "voca"/"voka"),然后正常说话即可;说一句休眠短语("sleep
voca" 或 "stop listening")即可重新进入休眠。

还支持一些命令(输入后按 Enter):`p` 切换"忙碌"状态,用于模拟语音
合成正在播放,以便在不需要 olli 参与的情况下测试打断短语("stop
talking");`w`/`s` 直接强制唤醒/休眠;单独按 Enter 显示当前状态;`q`
退出(Ctrl-C 也可以)。

一些有用的环境变量(主要用于在新机器上调优):
- `VOCA_INPUT_DEVICE=<索引>` —— 指定特定的 PortAudio 输入设备,而不是
  依赖系统的 ALSA/pipewire "default"(它不一定是你期望的麦克风 ——
  用任意 PortAudio 工具列出设备来查找索引)。
- `VOCA_DEBUG=1` —— 将麦克风能量水平以及短语/转录事件打印到 stderr,
  用于根据你所在房间的环境噪音调整 voca.cpp 中的能量门限阈值。

---

## 平台兼容性

| 操作系统 | 状态 |
|---|---|
| **Linux** | 支持 —— 本项目就是在这个平台上构建和测试的。 |
| **macOS** | 很可能可以运行,但未经测试。PortAudio 和 whisper.cpp 都原生支持 macOS,`voca.cpp` 中使用的 `fork()`/`execlp()`(见下文)是 POSIX 标准,在 macOS 上同样可用。唯一会悄悄失效的地方:唤醒/休眠确认提示音会调用 Linux 特有的 `aplay` 命令(见 `voca.cpp` 中的 `playBeepBlocking()`),macOS 上没有这个命令 —— `execlp` 会找不到它,提示音就干脆不会播放(不会崩溃,目前也不会记录错误),其余功能都能正常工作。把那一处 `execlp` 调用换成 macOS 自带的 `afplay`(参数形式相同)就能补上这个缺口。macOS 上没有 CUDA(Apple 多年前就已放弃对 NVIDIA GPU 的支持)—— whisper.cpp 在那里支持 Metal GPU 加速作为替代,只是本项目的 `CMakeLists.txt` 没有接入。 |
| **Windows(原生)** | 目前不支持。`voca.cpp` 在提示音播放机制中使用了纯 POSIX 的 API(`fork()`、`<unistd.h>`、`<sys/wait.h>`、`<fcntl.h>`),原生 Windows(MSVC/MinGW)上没有这些 —— 除非把这套机制换成 Windows 原生的方案(例如 `CreateProcess` 加 Windows 多媒体 API),否则无法编译。PortAudio 和 whisper.cpp 本身都很好地支持 Windows,所以这个问题特指提示音的实现,不涉及整个流程的其余部分。 |
| **Windows(WSL)** | 支持 —— WSL 是真正的 Linux 环境,所以和 Linux 情况相同。WSL2 下可以做 CUDA 的 GPU 直通,但本项目尚未对此进行测试。 |

这反映的是整个 `olli` 生态系统中早已存在的假设,并不是这里新引入的
东西 —— `lira_cpp`/`tts.cpp`(文字转语音的那一半)也做出了相同的
`fork()`/`execlp()` 调用命令行工具的选择(调用 `espeak-ng`/`aplay`),
因此"耳朵与声音"这一对的两半共享同样的 Linux 优先设计,以及日后如果
需要移植时同样的路径。

---

## 在你自己的代码中使用 `Voca`

```cpp
#include "voca.hpp"
#include <iostream>

int main() {
    Voca::Callbacks callbacks;
    callbacks.onWake  = [](const std::string& trigger) { std::cout << "woke up (" << trigger << ")\n"; };
    callbacks.onSleep = []() { std::cout << "back asleep\n"; };
    // onInterrupt 会在暂停期间听到 "stop talking" 时触发 —— 例如可以在这里停止你自己的语音合成。

    Voca person_talking("models/ggml-small.en.bin", callbacks);
    if (!person_talking.start()) return 1;   // 模型或麦克风加载失败

    while (true) {
        while (person_talking.textAvailable()) {
            std::string words = person_talking.getNextLine();
            std::cout << "heard: " << words << "\n";   // 每次一句完整的话
        }
        // ...你自己循环里的其他工作写在这里...
    }
}
```

对于常见用例,这就是全部接口:用四个事件
(wake/sleep/interrupt/transcript —— 全部可选,只需接入你需要的那些)
的回调来构造对象,调用一次 `start()`,之后要么在 `onTranscript` 触发
时作出反应,要么轮询 `textAvailable()`/`getNextLine()` —— 两者传递的
是同样的文本,选哪个取决于你的循环结构。在你自己的语音合成播放期间
调用 `person_talking.pause()`,这样 Voca 就不会听到自己的声音,播放
结束后调用 `resume()`。其余内容请参阅 `voca.hpp` 中类级别的注释
(`isRunning()`、用于手动强制状态的 `wake()`/`sleep()` 等)。

---

## 源码结构

```
source/
├── voca.hpp         Voca 类声明:公开 API + 回调。
├── voca.cpp         麦克风采集、基于能量门限的语句分割、whisper.cpp
│                    转录,以及 wake/sleep/interrupt 状态机。
├── main.cpp          交互式 demo 的入口点。
└── CMakeLists.txt    构建定义(voca 库 + voca_demo 可执行文件;通过
                       FetchContent 获取 whisper.cpp,链接 PortAudio)。

models/
└── fetch-model.sh    下载 ggml 模型(未纳入 git 版本控制)。

build/
├── cmak.sh          快捷方式:cmake -S ../source -B ../build .
└── m                快捷方式:make -j 8
```

---

## 许可证

GNU General Public License v3.0 —— 详见 [LICENSE](LICENSE)。
