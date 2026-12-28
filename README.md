# ViPER4Host Sakura

面向 Windows x64 的 ViPERDSP 音频效果器。JUCE Standalone、VST2 和 VST3 共用同一套处理器、多语言编辑器和参数。仅供个人非商业用途。

![Sakura 音色页与双声道电平历史](Assets/Preview.png)

## 开始使用

| 版本 | 文件 | 使用方法 |
| --- | --- | --- |
| 独立版 | `Standalone/ViPER4Host Sakura.exe` | 直接运行。在 JUCE 的 **Options → Audio/MIDI Settings** 中选择输入和输出设备。 |
| VST2 | `VST2/ViPER4Host Sakura.dll` | 放入 64 位宿主配置的 VST2 插件目录，然后重新扫描。 |
| VST3 | `VST3/ViPER4Host Sakura.vst3` | 将整个 `.vst3` 目录放入宿主扫描的 VST3 目录，例如 `C:\Program Files\Common Files\VST3`。保留 Contents 及其子目录。 |

独立版使用 JUCE 自带的设备管理、静音保护和状态保存。它处理所选音频输入，没有自动接管 Windows 的系统声音。把播放器的输出路由到可用的环回或虚拟音频输入后，选择该输入及实际耳机输出。为防止啸叫，先调低音量并确认输入没有接回输出，再解除 **Mute audio input**。独立版界面中的 Options 按钮属于 JUCE。

## 调音

1. 顶栏语言菜单可以切换简体中文、英语和日语。语言随工程或独立版状态保存，不占用宿主自动化参数。JUCE 自带的设备设置与宿主参数名称保留原文。最右侧按钮切换总旁路。
2. 卡片开关独立控制模块。旋钮和滑杆支持拖动、双击复位及点击数值精确输入。模式和谐波阶数用分段按钮选择。十段均衡器用垂直推子，声道平衡使用以零为中心的水平滑杆。Subwoofer 模式使用固定频点，此时频率旋钮自动禁用。
3. 左侧显示最近 10 秒的左右声道峰值轨迹和实时电平。干湿比在延迟对齐的原声和效果声之间混合。输出增益、声道平衡与限幅器位于效果通路中，干声保持原电平。旁路保留延迟补偿。
4. 插件参数可由宿主自动化，随工程保存。独立版可通过 JUCE 的 Options 菜单保存和加载状态。

| 页面 | 上游效果 |
| --- | --- |
| 音色 | ViPER Bass、ViPER Clarity、电子管、混响 |
| 增强 | 单声道低音、心理声学低音、频谱扩展、Analog X |
| 空间 | 声场环绕、差分环绕、三段立体声宽度、Cure 耳机串音 |
| 均衡 | 31 Hz 至 16 kHz 十段图示均衡、单段动态 EQ（峰值、低架、高架） |
| 动态 | FET 压缩、三段压缩、回放增益、LUFS 响度控制 |
| 输出 | 动态系统、扬声器校正、左右增益和平衡、限幅上限 |

- 支持同进同出的单声道和立体声。单声道复制到双声道处理后取平均。工作采样率为 44.1 至 192 kHz，超出范围会显示“原声直通”。总线延迟为 256 个采样，在 48 kHz 下约为 5.33 ms。
- Analog X 启用或切换模型时，上游会静音预热约 0.25 秒。三段压缩和立体声宽度分频点为 200 Hz 与 4 kHz。差分环绕低通为 0 时关闭滤波。
- 本版没有接入外部卷积脉冲、DDC 系数、VHE 耳机环绕和 Pure Bass+。VST2 和 VST3 各自有独立的插件标识。

## 从源码构建

需要 Git、CMake 3.22 或更新版本、Ninja、支持 C++20 的 MSVC x64 工具链与 Windows SDK。已在 Visual Studio Build Tools 2026 和 CMake 4.0 上验证。

```powershell
git submodule update --init --recursive
.\build.cmd
```

脚本从 Visual Studio Installer 定位 x64 编译环境，编译 Release 版本和测试宿主，执行 CTest，再把文件放到 `out/Sakura-Win64`。不会写入系统插件目录。只编译插件时，可从 x64 开发者命令行执行以下命令。

```bat
chcp 65001
cmake -S . -B build-plugin -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-plugin --target ViPER4Host_All --parallel 8
cmake --install build-plugin --prefix out/Sakura-Win64
```

启用 `SAKURA_TESTS` 后，`ctest --test-dir build --output-on-failure` 会运行处理器测试和两个真实插件加载测试。`SakuraHost` 使用 JUCE 扫描、实例化、处理音频、自动化参数、恢复状态和创建编辑器。从 build 目录运行 `.\SakuraTests.exe --screenshots` 会导出六张页面截图、三张语言截图和一张最小尺寸截图。

## 来源与使用限制

- [ViPERDSP](https://github.com/likelikeslike/ViPERDSP) 固定为 `37efd717b34e45889de118d3948750fc79619fba`，原作为 Zhuhang 与 ViPER520，逆向工程作者包括 Martmists、Iscle 与 likelikeslike。上游 README 声明仅供个人使用且禁止商用。
- [JUCE](https://github.com/juce-framework/JUCE) 9.0.4 提供插件封装和独立版。JUCE 提供 AGPLv3 和商业许可选项，使用方式可能需要商业许可。
- [FST](https://git.iem.at/zmoelnig/FST) 提供 VST2 ABI 兼容头文件，采用 GPLv3 或更新版本。构建过程在生成目录中补全 JUCE 所需的固定长度数组，保留子模块原文件。发布前须自行核实相关代码许可、标识及商标要求。此构建未包含 Steinberg 的旧版 VST2 SDK。
- 源码中的声明见 `extern/ViPERDSP/README.md`、`extern/JUCE/LICENSE.md`、`extern/FST/README.md` 和 `extern/FST/LICENSE`。本地构建包的 Notices 目录保留上游说明与许可。
