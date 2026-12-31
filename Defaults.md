# ViPER4Host 参数默认值复核

共 359 项，含 69 个开关、22 个选择项和 268 个数值项。新实例全部开关关闭，保留效果路径、单位输出和 256 个采样的前瞻限幅。旧工程按原有版本 2 的状态恢复，保存的值优先。复位单个参数会使用这里的新值。

## 怎样查表

- 用宿主参数 ID 搜索。表按功能分组，序号为 `Source/ParameterList.inc` 展开后的原始位置，从 1 开始。数组下标和选择索引从 0 开始。
- “插件默认”单值表示沿用仓库基线 `a9c4c23`，箭头右侧的粗体是新值。共调整 116 项。Windows、Android 两列按无用户设置的应用初值填写，必要时列出单位转换前的量。“无”表示该端没有对应字段。
- 依次采用两端一致且可用的值、合理的 Windows 值、含义明确的 DSP 初值、音频对比结果。所有开关优先满足全关要求。未启用的参数仍可编辑和保存。
- “处理值”表示打开对应模块、选中该组和所需模式时的有效设置。关闭模块时 DSP 可以跳过写入。× 为线性倍率，Q、模式和原始系数无量纲。dB 增益换线性幅度用 `10^(dB/20)`，百分数除以 100。
- 压缩阈值、拐点和补偿用 `dB × ln(10) / 20`，压缩时间用秒，动态均衡接口仍收毫秒。两端把压缩量取负存作系数 `s`。手动拐点下，阈上输出斜率为 `1+s`，所以常规压缩比 `R:1` 对应 `s = 1/R − 1`。开启自动拐点后 DSP 改用内部斜率。自动启动和释放的“最大”值参与峰均比公式，并非硬性时间上限。

## 依据与版本

- **Windows** 使用 [ViPER4Windows @ 24d31c7](https://github.com/likelikeslike/ViPER4Windows/tree/24d31c7b786ce803a4a2877dd5127b129c668d58/ViPER4Windows/lib/models)。对照 [viper_state.dart](https://github.com/likelikeslike/ViPER4Windows/blob/24d31c7b786ce803a4a2877dd5127b129c668d58/ViPER4Windows/lib/models/viper_state.dart) 的 `ModeState`、`loadSettings`、`setEQBandCount`、`addDynEqBand`，[shared_params.dart](https://github.com/likelikeslike/ViPER4Windows/blob/24d31c7b786ce803a4a2877dd5127b129c668d58/ViPER4Windows/lib/models/shared_params.dart) 的共享内存写入，[viper_units.dart](https://github.com/likelikeslike/ViPER4Windows/blob/24d31c7b786ce803a4a2877dd5127b129c668d58/ViPER4Windows/lib/models/viper_units.dart) 的换算及 [eq_presets.dart](https://github.com/likelikeslike/ViPER4Windows/blob/24d31c7b786ce803a4a2877dd5127b129c668d58/ViPER4Windows/lib/models/eq_presets.dart) 的标签。该提交的输出结构只有门限、音量和平衡。
- **Android** 使用 [ViPER4Android @ c1761a0](https://github.com/likelikeslike/ViPER4Android/tree/c1761a07523480963a590e138c80ff8a54e21530/app/src/main/java/com/llsl/viper4android)。从 [EffectStates.kt](https://github.com/likelikeslike/ViPER4Android/blob/c1761a07523480963a590e138c80ff8a54e21530/app/src/main/java/com/llsl/viper4android/effect/EffectStates.kt) 经 [EffectPrefs.kt](https://github.com/likelikeslike/ViPER4Android/blob/c1761a07523480963a590e138c80ff8a54e21530/app/src/main/java/com/llsl/viper4android/effect/EffectPrefs.kt) 的 `loadEffectStateFromPrefs` 读取 [EffectGroups.kt](https://github.com/likelikeslike/ViPER4Android/blob/c1761a07523480963a590e138c80ff8a54e21530/app/src/main/java/com/llsl/viper4android/effect/EffectGroups.kt) 的缺省值。动态低音的四个频率在结构体中都是 0，加载首选项后变为 100、5600、40、80 Hz。再核对 [MainViewModel.kt](https://github.com/likelikeslike/ViPER4Android/blob/c1761a07523480963a590e138c80ff8a54e21530/app/src/main/java/com/llsl/viper4android/ui/screens/main/MainViewModel.kt) 的新增频段、[BuiltinPresets.kt](https://github.com/likelikeslike/ViPER4Android/blob/c1761a07523480963a590e138c80ff8a54e21530/app/src/main/java/com/llsl/viper4android/effect/BuiltinPresets.kt) 的频标、[CompressorUnits.kt](https://github.com/likelikeslike/ViPER4Android/blob/c1761a07523480963a590e138c80ff8a54e21530/app/src/main/java/com/llsl/viper4android/effect/CompressorUnits.kt) 和 [ViperParamsSerializer.kt](https://github.com/likelikeslike/ViPER4Android/blob/c1761a07523480963a590e138c80ff8a54e21530/app/src/main/java/com/llsl/viper4android/viper/ViperParamsSerializer.kt)。
- **处理器** 以本项目固定的 [ViPERDSP @ 37efd71](https://github.com/likelikeslike/ViPERDSP/tree/37efd717b34e45889de118d3948750fc79619fba) 为准。核对 [参数结构](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/include/ViPERParams.h)、[各组写入和处理顺序](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/viper/ViPER.cpp)、[FET](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/viper/effects/FETCompressor.cpp)、[多段](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/viper/effects/MultibandCompressor.cpp)、[动态均衡](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/viper/effects/DynamicEQ.cpp)、[图形频率表](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/viper/utils/MinPhaseIIRCoeffs.cpp)、[动态低音](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/viper/utils/DynamicBass.cpp)、[分频](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/viper/utils/PolesFilter.cpp)、[混响](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/viper/utils/CRevModel.cpp) 和[回放增益](https://github.com/likelikeslike/ViPERDSP/blob/37efd717b34e45889de118d3948750fc79619fba/viper/effects/PlaybackGain.cpp)。应用列仅描述应用状态和下发值，音频结果来自本项目。
- **本地映射** 见 `Source/Parameters.cpp` 的 `makeLayout`、`Source/Processor.cpp` 的 `configureCompressor`、`configure` 和 `render`、`Source/Correction.cpp` 的 `process`、`Source/DspAdapters.cmake` 的构建适配。滤波器实现位于子模块的 `viper/effects` 和 `viper/utils`。

## 争议项的音频对比

除特别注明外，在 48 kHz 下使用同相立体声正弦，峰值 0.125，块长 256，预热 2 秒后比较最后 1 秒左声道与输入的 RMS。只开启被测模块，输出与限幅上限均为 0 dB。应用列中的候选参数也在同一插件处理链中复现。复测见 `Tests/ParameterCoverage.inc` 中的 `sineResponse`、`bassDefaultTests`、`levelDefaultTests` 和 `bankAudioTests`。

| 项目 | 比较结果 | 取舍 |
| --- | --- | --- |
| 低音 | 立体声、单声道在 40 Hz 均 +2.05 dB。动态低音在 25 / 40 / 100 / 1000 Hz 分别为 +2.69 / +2.42 / +0.49 / +0.02 dB。 | 三个模块分别试听，避免同时开启叠加。 |
| 动态低音 | 两端应用初值在 40 / 100 Hz 为 +11.91 / −7.18 dB。完整分频、3% 强度下，将两个侧增益从 50% 改到 90%，40 Hz 从 −3.24 变为 +2.42 dB。 | 采用 500 / 5600、40 / 80 Hz。侧增益候选对比直接测量 `DynamicSystem`。 |
| FET | 1 kHz、峰值 0.5，手动 3:1、原始 −0.67、原始 −1 分别为 −7.97、−8.01、−11.95 dB。 | 手动 3:1 保留阈上动态。切到原始模式，差异约 0.04 dB。 |
| 多段 | 各段关闭、仅开启模块，5 kHz 三段 −0.01 dB，五段 −6.78 dB。 | 保留三段起步。五段模式仍可选，关闭各段不绕过分频器。 |
| 混响 | 关闭湿声，1 kHz 干声 50% 为 0 dB，100% 为 +6.02 dB。湿声设为 17% 后，直达声保持，随后出现反射。 | 采用模型湿声和外层单位干声。 |
| 回放增益 | 2.2 kHz、峰值 0.01，最大 1× 保持原电平，2× 提升 6.02 dB。峰值 0.5 时，2× 上限下衰减 2.22 dB。 | 采用 2×，兼顾弱信号和强信号。 |
| 声场与频谱 | 直接测量 DSP。展宽 0、纵深 200 时，1 kHz 中央 1× 和 1.5× 分别约 +2.20 和 +5.72 dB。9 kHz 下激励 0 与输入相同，1× 约 +0.27 dB。 | 中央取 1×，激励取 1×。 |

## 逐项索引

[总线与输出](#总线与输出) · [低音与谐波](#低音与谐波) · [动态低音](#动态低音) · [音色](#音色) · [空间与耳机](#空间与耳机) · [混响](#混响) · [校正与文件](#校正与文件) · [回放增益与响度](#回放增益与响度) · [图形均衡](#图形均衡) · [10 段图形均衡](#10-段图形均衡) · [15 段图形均衡](#15-段图形均衡) · [25 段图形均衡](#25-段图形均衡) · [31 段图形均衡](#31-段图形均衡) · [动态均衡](#动态均衡) · [压缩器路由与分频](#压缩器路由与分频) · [FET 压缩](#fet-压缩) · [低频压缩](#低频压缩) · [中低频压缩](#中低频压缩) · [中频压缩](#中频压缩) · [中高频压缩](#中高频压缩) · [高频压缩](#高频压缩)

### 总线与输出

插件总旁路、全局干湿比和声道卡片开关由 ViPER4Host 管理。应用总使能的方向与旁路相反，Windows 在没有保存值时为开，Android 为关。声道卡片关闭时使用居中和两侧单位增益。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 1 | `bypass` | 关 | `宿主旁路` | 无 | 无 | 湿路可用 | 依全关要求关闭旁路，随后打开任一模块即可试听。 |
| 2 | `mix` | 100% | `宿主混合` | 无 | 无 | 湿路系数 1 | 选择完整效果路，干路已补偿 256 个采样。 |
| 3 | `output` | 0 dB | `out.volume` | 1 | 1 | 线性 1 | 单位增益，避免改变输入电平。 |
| 89 | `channelOn` | 关 | `宿主声道开关` | 无 | 无 | 不覆盖声道增益 | 默认关闭，不额外修正声道。 |
| 90 | `leftGain` | 0 dB | `out.leftGain` | 无 | 1 | 线性 1 | 左声道保持原电平，Android 和本地 DSP 均为单位增益。 |
| 92 | `rightGain` | 0 dB | `out.rightGain` | 无 | 1 | 线性 1 | 右声道保持原电平，Android 和本地 DSP 均为单位增益。 |
| 91 | `pan` | 0% | `out.channelPan` | 0 | 0 | 0，左右均为 1 | 中央位置不衰减任一声道。 |
| 93 | `ceiling` | 0 dB | `out.limiter` | 1 | 1 | 门限 1 | 0 dB 对应满刻度。效果路径固定使用前瞻限幅器。 |

### 低音与谐波

立体声和单声道低音使用不同通路。自然模式的强度乘在低通支路上，不能把 0.5× 理解为总音量减半。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 4 | `bassOn` | 关 | `bass.enable` | 关 | 关 | false | 按需启用立体声低音，避免叠加提升。 |
| 5 | `bassMode` | Natural [索引 0] | `bass.mode` | 0 | 0 | 0，Natural | 自然模式可用频率和强度两个控件。 |
| 6 | `bassFreq` | 80 Hz → **60 Hz** | `bass.frequency` | 60 Hz | 60 Hz | 60 Hz | 沿用两端和滤波器的低通起点。 |
| 7 | `bassGain` | 1.2× → **0.5×** | `bass.gain` | 0.5× | 0.5× | 0.5× | 沿用两端的最低强度，40 Hz 实测约 +2.05 dB。 |
| 94 | `bassAntiPop` | 关 | `bass.antiPop` | 关 | 关 | false | 与两端一致，不加约一秒的淡入。 |
| 20 | `monoOn` | 关 | `bassMono.enable` | 关 | 关 | false | 按需启用单声道低音，避免叠加提升。 |
| 95 | `monoMode` | Natural [索引 0] | `bassMono.mode` | 0 | 0 | 0，Natural | 自然模式可用频率和强度两个控件。 |
| 21 | `monoFreq` | 70 Hz → **60 Hz** | `bassMono.frequency` | 60 Hz | 60 Hz | 60 Hz | 沿用两端和滤波器的低通起点。 |
| 22 | `monoGain` | 1× → **0.5×** | `bassMono.gain` | 0.5× | 0.5× | 0.5× | 沿用两端的最低强度，40 Hz 实测约 +2.05 dB。 |
| 96 | `monoAntiPop` | 关 | `bassMono.antiPop` | 关 | 关 | false | 与两端一致，不加约一秒的淡入。 |
| 23 | `psyOn` | 关 | `psychoacousticBass.enable` | 关 | 关 | false | 默认不生成额外低音谐波。 |
| 24 | `psyCut` | 90 Hz → **80 Hz** | `psychoacousticBass.cutoff` | 80 Hz | 80 Hz | 80 Hz | 采用两端相同的低频提取截止点。 |
| 25 | `psyIntensity` | 35% → **50%** | `psychoacousticBass.intensity` | 0.5 | 0.5 | 0.5 | 保留中等谐波强度。 |
| 26 | `psyOrder` | 3 | `psychoacousticBass.harmonicOrder` | 3 阶 | 3 阶 | 3 阶 | 保留实际阶数，不以选项索引传递。 |
| 27 | `psyOriginal` | 85% → **100%** | `psychoacousticBass.originalLevel` | 1 | 1 | 1 | 开启后仍保留原低音。 |

### 动态低音

两端应用的实际起点相同。固定 DSP 在 X 低频 ≤120 Hz 时只处理左右和信号的低通支路，Y 和侧增益不起作用。完整分频下，`PolesFilter` 的第二、第三路相加会消去 X 高频，保留这个参数供工程回读。两个侧增益都等于 1 时，Y 频率也会相消。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 84 | `systemOn` | 关 | `dynamicSystem.enable` | 关 | 关 | false | 按需启用独立动态低音。 |
| 85 | `strength` | 10% → **3%** | `dynamicSystem.strength` | 0.5 | 0.5 | 0.03 → 1.6× | 完整分频下乘数为 1 + 20s。照搬 50% 会得到 11×。 |
| 101 | `xLow` | 300 Hz → **500 Hz** | `dynamicSystem.xLow` | 100 Hz | 100 Hz | 500 Hz | 进入完整分频。对比 300 Hz，500 Hz 在 100 Hz 衰减更少。 |
| 102 | `xHigh` | 6000 Hz → **5600 Hz** | `dynamicSystem.xHigh` | 5600 Hz | 5600 Hz | 5600 Hz | 跟随两端。相加抵消，不能据此声称有独立听感。 |
| 103 | `yLow` | 60 Hz → **40 Hz** | `dynamicSystem.yLow` | 40 Hz | 40 Hz | 40 Hz | 保留两端低频分界，配合非单位侧增益。 |
| 104 | `yHigh` | 160 Hz → **80 Hz** | `dynamicSystem.yHigh` | 80 Hz | 80 Hz | 80 Hz | 两端一致。相较 160 Hz，20–25 Hz 增幅更小。 |
| 86 | `sideLow` | 70% → **90%** | `dynamicSystem.sideGainLow` | 0.5 | 0.5 | 0.9 × Y 第二路 | 两路取 0.5 会使 40 Hz 约 −3.24 dB，取 0.9 保留提升和可调性。 |
| 87 | `sideHigh` | 90% | `dynamicSystem.sideGainHigh` | 0.5 | 0.5 | 0.9 × Y 第一路 | 两路取 0.5 会使 40 Hz 约 −3.24 dB，取 0.9 保留提升和可调性。 |

### 音色

激励、清晰度和低音的倍率都作用于相应的效果分支。模式编号直传，电子管百分数除以 100。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 8 | `clarityOn` | 关 | `clarity.enable` | 关 | 关 | false | 默认不增强高频细节。 |
| 9 | `clarityMode` | Natural [索引 0] | `clarity.mode` | 0 | 0 | 0，Natural | 两端选择自然模式的细节增强。 |
| 10 | `clarityGain` | 0.35× → **0.5×** | `clarity.gain` | 0.5× | 0.5× | 0.5× | 两端同值，避免用结构体的零强度。 |
| 11 | `tubeOn` | 关 | `tubeSimulator.enable` | 关 | 关 | false | 默认不加入电子管染色。 |
| 12 | `tubeType` | 12AX7 [索引 0] | `tubeSimulator.model` | 0 | 0 | 0，12AX7 | 沿用两端和 DSP 的首个管型。 |
| 13 | `tubeDrive` | 45% → **50%** | `tubeSimulator.drive` | 0.5 | 0.5 | 0.5 | 采用两端和 DSP 一致的中等驱动。 |
| 14 | `tubeMix` | 30% | `tubeSimulator.mix` | 0.3 | 0.3 | 0.3 | 采用两端和 DSP 一致的部分混合。 |
| 28 | `spectrumOn` | 关 | `spectrumExtension.enable` | 关 | 关 | false | 默认不生成额外高频谐波。 |
| 29 | `spectrumFreq` | 7000 Hz → **7600 Hz** | `spectrumExtension.strength` | 7600 Hz | 7600 Hz | 7600 Hz | 这里是参考频率。与 DSP 的高通起点一致。 |
| 30 | `exciter` | 1× | `spectrumExtension.exciter` | 0 | 0 | 1× | 0 会使谐波支路静音。1× 保留谐波发生器本身的幅度。 |
| 31 | `analogOn` | 关 | `analogX.enable` | 关 | 关 | false | 默认不加模拟染色，避免触发预热。 |
| 32 | `analogMode` | Light [索引 0] | `analogX.mode` | 0 | 0 | 0，Light | 沿用两端最轻的模型。 |

### 空间与耳机

声场的中央和展宽控制和差信号。展宽为 0 时，中央倍率 1 使和、差两路系数均为 0.5。纵深有独立延时反馈，开启整个模块仍会改变信号。立体声宽度的 100% 表示各段侧信号不缩放。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 33 | `fieldOn` | 关 | `fieldSurround.enable` | 关 | 关 | false | 默认不改变声像和纵深。 |
| 34 | `widen` | 1× → **0×** | `fieldSurround.widening` | 0× | 0× | 0，差路系数 0.5 | 展宽为 0，保持差声道基准。 |
| 35 | `centre` | 1× | `fieldSurround.midImage` | 1.5 | 1.5 | 1×，和路系数 0.5 | 采用 Stereo3DSurround 初值，避免再给同相信号增加 3.52 dB。 |
| 36 | `depth` | 350 → **200** | `fieldSurround.depth` | 200 | 200 | 200，反馈约 0.224 | 两端采用最小可调纵深。DSP 构造值 0 超出宿主范围。 |
| 37 | `diffOn` | 关 | `diffSurround.enable` | 关 | 关 | false | 默认不引入声道间延时。 |
| 38 | `diffSide` | Right [索引 0] | `diffSurround.reverse` | false | false | false，右声道 | 不反转默认的延时方向。 |
| 39 | `delayMs` | 8 ms → **5 ms** | `diffSurround.delay` | 5 ms | 5 ms | 5 ms，48 kHz 下 240 帧 | 沿用两端，DSP 构造值 0 不在范围内。 |
| 40 | `diffWet` | 80% → **100%** | `diffSurround.wetDryMix` | 1 | 1 | 1 | 延时声道使用完整延时信号。 |
| 41 | `diffLP` | 0 Hz | `diffSurround.lpCutoff` | 0 Hz | 0 Hz | 0，关闭 | 0 是有效的低通关闭值。 |
| 42 | `imageOn` | 关 | `stereoImager.enable` | 关 | 关 | false | 默认不经过三段分频。 |
| 43 | `lowWidth` | 85% → **100%** | `stereoImager.lowWidth` | 1 | 1 | 侧路 1× | 保持低频侧声道原宽。 |
| 44 | `midWidth` | 110% → **100%** | `stereoImager.midWidth` | 1 | 1 | 侧路 1× | 保持中频侧声道原宽。 |
| 45 | `highWidth` | 125% → **100%** | `stereoImager.highWidth` | 1 | 1 | 侧路 1× | 保持高频侧声道原宽。 |
| 98 | `imageLow` | 200 Hz | `stereoImager.lowCrossover` | 200 Hz | 200 Hz | 200 Hz | 两端与本地三段分频一致。 |
| 99 | `imageHigh` | 4000 Hz | `stereoImager.highCrossover` | 4000 Hz | 4000 Hz | 4000 Hz | 两端与本地三段分频一致。 |
| 46 | `cureOn` | 关 | `cure.enable` | 关 | 关 | false | 默认不混入对侧信号。 |
| 47 | `curePreset` | 700 / 60 [索引 1] → **650 / 95 [索引 0]** | `cure.strength / crossfeedPreset` | 0 | 0 | 0 → 650 / 95 | 沿用首档。DSP 将编号映射到截止频率和反馈参数。 |
| 105 | `vheOn` | 关 | `headphoneSurround.enable` | 关 | 关 | false | 默认不加载到音频通路，仅适用 44.1 / 48 kHz。 |
| 106 | `vheLevel` | 0 [索引 0] | `headphoneSurround.quality` | 0 | 0 | 内核 0 | 0 是首档有效内核，由独立开关控制启用。 |

### 混响

两端序列化时直接写入浮点值。`Reverberation` 初始化将湿声设为 0。启用时选用 `CRevModel` 的房间、阻尼、宽度、湿声初值，干声取外层的单位增益。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 15 | `reverbOn` | 关 | `reverb.enable` | 关 | 关 | false | 默认不加入反射或尾音。 |
| 16 | `room` | 40% → **50%** | `reverb.roomSize` | 0 | 0 | 0.5 → 反馈 0.84 | 模型采用 0.5，反馈为 0.7 + 0.28r，避免最小房间。 |
| 17 | `damp` | 45% → **50%** | `reverb.damp` | 0.5 | 0.5 | 0.5 → 0.2 | 模型与两端一致，内部乘 0.4。 |
| 18 | `width` | 80% → **100%** | `reverb.width` | 0 | 0 | 1，湿声不串混 | 沿用模型宽度，保留左右反射差异。 |
| 19 | `wet` | 14% → **17%** | `reverb.wet` | 0 | 0 | 0.17 → 0.51 | 0 没有尾音。0.167 就近取整到 17%，内部乘 3。 |
| 97 | `reverbDry` | 50% | `reverb.dry` | 1 | 1 | 0.5 → 1× | 干声内部乘 2，照搬两端会增加 6.02 dB。 |

### 校正与文件

空实例没有内嵌 IR 或 DDC 文件。加载文件不等于打开模块。`Correction::process` 按采样率检查文件并处理卷积、VHE 和 DDC。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 107 | `irOn` | 关 | `convolver.enable` | 关 | 关 | false | 保持关闭，没有匹配的脉冲文件时直通。 |
| 108 | `irCross` | 0% | `convolver.crossChannel` | 0 | 0 | 0 | 0 保持各自声道，不交换脉冲输出。 |
| 109 | `ddcOn` | 关 | `ddc.enable` | 关 | 关 | false | 没有适配耳机的系数时直通，仅适用 44.1 / 48 kHz。 |
| 88 | `speakerOn` | 关 | `speakerCorrection.enable` | 关 | 关 | false | 不预设扬声器校正，避免对耳机套用。 |

### 回放增益与响度

回放增益的强度、上限和目标都是线性量。LUFS 模块直接接收响度目标和 dB 上限。两者均需单独打开。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 77 | `playOn` | 关 | `playbackGainControl.enable` | 关 | 关 | false | 默认不改变节目动态。 |
| 78 | `playStrength` | 1.5× → **1×** | `playbackGainControl.strength` | 1× | 1× | 1 → 0.5 | 与两端一致，内部比例为 1 / (1 + 强度)。 |
| 79 | `playMax` | 2× | `playbackGainControl.maxGain` | 1× | 1× | 2× | 上限 1 只能压低响声。2 可提升弱信号，最大约 +6.02 dB。 |
| 80 | `playLevel` | 75% → **100%** | `playbackGainControl.outputThreshold` | 1 | 1 | 1 | 两端均取单位目标，避免额外衰减。 |
| 81 | `lufsOn` | 关 | `lufs.enable` | 关 | 关 | false | 默认不改变节目响度。 |
| 82 | `target` | -16 LUFS → **-14 LUFS** | `lufs.target` | -14 LUFS | -14 LUFS | -14 LUFS | 采用两端的响度起点。 |
| 83 | `maxGain` | 4 dB → **6 dB** | `lufs.maxGain` | 6 dB | 6 dB | 6 dB | 与两端一致，限制响度提升。 |
| 100 | `lufsSpeed` | Normal [索引 1] | `lufs.speed` | 1 | 1 | 1，Normal | 沿用正常速度，构建适配保留合法速度值。 |

### 图形均衡

插件保存四套独立曲线，共 81 个增益。两端启动时只有 10 段，首次切到未使用的段数时填 0。以下 `eq.bands` 的下标从 0 开始，所属频率表由本节小标题区分。0 dB 是平直的设定曲线，DSP 的并联 IIR 滤波组仍有自身频响。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 48 | `eqOn` | 关 | `eq.enable` | 关 | 关 | false | 默认绕过图形均衡滤波组。 |
| 110 | `eqBands` | 10 [索引 0] | `eq.bandCount` | 10 段 | 10 段 | 索引 0 → 10 段 | 两端默认 10 段，其余三组保持独立。 |

### 10 段图形均衡

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 49 | `eq31` | 0 dB | `eq.bands[0]` | 0 dB | 0 dB | 31 Hz，0 dB | 首组从平直曲线开始。 |
| 50 | `eq62` | 0 dB | `eq.bands[1]` | 0 dB | 0 dB | 62 Hz，0 dB | 首组从平直曲线开始。 |
| 51 | `eq125` | 0 dB | `eq.bands[2]` | 0 dB | 0 dB | 125 Hz，0 dB | 首组从平直曲线开始。 |
| 52 | `eq250` | 0 dB | `eq.bands[3]` | 0 dB | 0 dB | 250 Hz，0 dB | 首组从平直曲线开始。 |
| 53 | `eq500` | 0 dB | `eq.bands[4]` | 0 dB | 0 dB | 500 Hz，0 dB | 首组从平直曲线开始。 |
| 54 | `eq1k` | 0 dB | `eq.bands[5]` | 0 dB | 0 dB | 1000 Hz，0 dB | 首组从平直曲线开始。 |
| 55 | `eq2k` | 0 dB | `eq.bands[6]` | 0 dB | 0 dB | 2000 Hz，0 dB | 首组从平直曲线开始。 |
| 56 | `eq4k` | 0 dB | `eq.bands[7]` | 0 dB | 0 dB | 4000 Hz，0 dB | 首组从平直曲线开始。 |
| 57 | `eq8k` | 0 dB | `eq.bands[8]` | 0 dB | 0 dB | 8000 Hz，0 dB | 首组从平直曲线开始。 |
| 58 | `eq16k` | 0 dB | `eq.bands[9]` | 0 dB | 0 dB | 16000 Hz，0 dB | 首组从平直曲线开始。 |

### 15 段图形均衡

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 111 | `eq15_1` | 0 dB | `eq.bands[0]` | 切入 0 dB | 切入 0 dB | 25 Hz，0 dB | 切入本组时不预加增益。 |
| 112 | `eq15_2` | 0 dB | `eq.bands[1]` | 切入 0 dB | 切入 0 dB | 40 Hz，0 dB | 切入本组时不预加增益。 |
| 113 | `eq15_3` | 0 dB | `eq.bands[2]` | 切入 0 dB | 切入 0 dB | 63 Hz，0 dB | 切入本组时不预加增益。 |
| 114 | `eq15_4` | 0 dB | `eq.bands[3]` | 切入 0 dB | 切入 0 dB | 100 Hz，0 dB | 切入本组时不预加增益。 |
| 115 | `eq15_5` | 0 dB | `eq.bands[4]` | 切入 0 dB | 切入 0 dB | 160 Hz，0 dB | 切入本组时不预加增益。 |
| 116 | `eq15_6` | 0 dB | `eq.bands[5]` | 切入 0 dB | 切入 0 dB | 250 Hz，0 dB | 切入本组时不预加增益。 |
| 117 | `eq15_7` | 0 dB | `eq.bands[6]` | 切入 0 dB | 切入 0 dB | 400 Hz，0 dB | 切入本组时不预加增益。 |
| 118 | `eq15_8` | 0 dB | `eq.bands[7]` | 切入 0 dB | 切入 0 dB | 630 Hz，0 dB | 切入本组时不预加增益。 |
| 119 | `eq15_9` | 0 dB | `eq.bands[8]` | 切入 0 dB | 切入 0 dB | 1000 Hz，0 dB | 切入本组时不预加增益。 |
| 120 | `eq15_10` | 0 dB | `eq.bands[9]` | 切入 0 dB | 切入 0 dB | 1600 Hz，0 dB | 切入本组时不预加增益。 |
| 121 | `eq15_11` | 0 dB | `eq.bands[10]` | 切入 0 dB | 切入 0 dB | 2500 Hz，0 dB | 切入本组时不预加增益。 |
| 122 | `eq15_12` | 0 dB | `eq.bands[11]` | 切入 0 dB | 切入 0 dB | 4000 Hz，0 dB | 切入本组时不预加增益。 |
| 123 | `eq15_13` | 0 dB | `eq.bands[12]` | 切入 0 dB | 切入 0 dB | 6300 Hz，0 dB | 切入本组时不预加增益。 |
| 124 | `eq15_14` | 0 dB | `eq.bands[13]` | 切入 0 dB | 切入 0 dB | 10000 Hz，0 dB | 切入本组时不预加增益。 |
| 125 | `eq15_15` | 0 dB | `eq.bands[14]` | 切入 0 dB | 切入 0 dB | 16000 Hz，0 dB | 切入本组时不预加增益。 |

### 25 段图形均衡

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 126 | `eq25_1` | 0 dB | `eq.bands[0]` | 切入 0 dB | 切入 0 dB | 20 Hz，0 dB | 切入本组时不预加增益。 |
| 127 | `eq25_2` | 0 dB | `eq.bands[1]` | 切入 0 dB | 切入 0 dB | 31.5 Hz，0 dB | 按 DSP 精确频点，应用标签均简写为 31 Hz。 |
| 128 | `eq25_3` | 0 dB | `eq.bands[2]` | 切入 0 dB | 切入 0 dB | 40 Hz，0 dB | 切入本组时不预加增益。 |
| 129 | `eq25_4` | 0 dB | `eq.bands[3]` | 切入 0 dB | 切入 0 dB | 50 Hz，0 dB | 切入本组时不预加增益。 |
| 130 | `eq25_5` | 0 dB | `eq.bands[4]` | 切入 0 dB | 切入 0 dB | 80 Hz，0 dB | 切入本组时不预加增益。 |
| 131 | `eq25_6` | 0 dB | `eq.bands[5]` | 切入 0 dB | 切入 0 dB | 100 Hz，0 dB | 切入本组时不预加增益。 |
| 132 | `eq25_7` | 0 dB | `eq.bands[6]` | 切入 0 dB | 切入 0 dB | 125 Hz，0 dB | 切入本组时不预加增益。 |
| 133 | `eq25_8` | 0 dB | `eq.bands[7]` | 切入 0 dB | 切入 0 dB | 160 Hz，0 dB | 切入本组时不预加增益。 |
| 134 | `eq25_9` | 0 dB | `eq.bands[8]` | 切入 0 dB | 切入 0 dB | 250 Hz，0 dB | 切入本组时不预加增益。 |
| 135 | `eq25_10` | 0 dB | `eq.bands[9]` | 切入 0 dB | 切入 0 dB | 315 Hz，0 dB | 切入本组时不预加增益。 |
| 136 | `eq25_11` | 0 dB | `eq.bands[10]` | 切入 0 dB | 切入 0 dB | 400 Hz，0 dB | 切入本组时不预加增益。 |
| 137 | `eq25_12` | 0 dB | `eq.bands[11]` | 切入 0 dB | 切入 0 dB | 500 Hz，0 dB | 切入本组时不预加增益。 |
| 138 | `eq25_13` | 0 dB | `eq.bands[12]` | 切入 0 dB | 切入 0 dB | 800 Hz，0 dB | 切入本组时不预加增益。 |
| 139 | `eq25_14` | 0 dB | `eq.bands[13]` | 切入 0 dB | 切入 0 dB | 1000 Hz，0 dB | 切入本组时不预加增益。 |
| 140 | `eq25_15` | 0 dB | `eq.bands[14]` | 切入 0 dB | 切入 0 dB | 1250 Hz，0 dB | 切入本组时不预加增益。 |
| 141 | `eq25_16` | 0 dB | `eq.bands[15]` | 切入 0 dB | 切入 0 dB | 1600 Hz，0 dB | 切入本组时不预加增益。 |
| 142 | `eq25_17` | 0 dB | `eq.bands[16]` | 切入 0 dB | 切入 0 dB | 2500 Hz，0 dB | 切入本组时不预加增益。 |
| 143 | `eq25_18` | 0 dB | `eq.bands[17]` | 切入 0 dB | 切入 0 dB | 3150 Hz，0 dB | 切入本组时不预加增益。 |
| 144 | `eq25_19` | 0 dB | `eq.bands[18]` | 切入 0 dB | 切入 0 dB | 4000 Hz，0 dB | 切入本组时不预加增益。 |
| 145 | `eq25_20` | 0 dB | `eq.bands[19]` | 切入 0 dB | 切入 0 dB | 5000 Hz，0 dB | 切入本组时不预加增益。 |
| 146 | `eq25_21` | 0 dB | `eq.bands[20]` | 切入 0 dB | 切入 0 dB | 8000 Hz，0 dB | 切入本组时不预加增益。 |
| 147 | `eq25_22` | 0 dB | `eq.bands[21]` | 切入 0 dB | 切入 0 dB | 10000 Hz，0 dB | 切入本组时不预加增益。 |
| 148 | `eq25_23` | 0 dB | `eq.bands[22]` | 切入 0 dB | 切入 0 dB | 12500 Hz，0 dB | 切入本组时不预加增益。 |
| 149 | `eq25_24` | 0 dB | `eq.bands[23]` | 切入 0 dB | 切入 0 dB | 16000 Hz，0 dB | 切入本组时不预加增益。 |
| 150 | `eq25_25` | 0 dB | `eq.bands[24]` | 切入 0 dB | 切入 0 dB | 20000 Hz，0 dB | 切入本组时不预加增益。 |

### 31 段图形均衡

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 151 | `eq31_1` | 0 dB | `eq.bands[0]` | 切入 0 dB | 切入 0 dB | 20 Hz，0 dB | 切入本组时不预加增益。 |
| 152 | `eq31_2` | 0 dB | `eq.bands[1]` | 切入 0 dB | 切入 0 dB | 25 Hz，0 dB | 切入本组时不预加增益。 |
| 153 | `eq31_3` | 0 dB | `eq.bands[2]` | 切入 0 dB | 切入 0 dB | 31.5 Hz，0 dB | 按 DSP 精确频点，应用标签均简写为 31 Hz。 |
| 154 | `eq31_4` | 0 dB | `eq.bands[3]` | 切入 0 dB | 切入 0 dB | 40 Hz，0 dB | 切入本组时不预加增益。 |
| 155 | `eq31_5` | 0 dB | `eq.bands[4]` | 切入 0 dB | 切入 0 dB | 50 Hz，0 dB | 切入本组时不预加增益。 |
| 156 | `eq31_6` | 0 dB | `eq.bands[5]` | 切入 0 dB | 切入 0 dB | 63 Hz，0 dB | 切入本组时不预加增益。 |
| 157 | `eq31_7` | 0 dB | `eq.bands[6]` | 切入 0 dB | 切入 0 dB | 80 Hz，0 dB | 切入本组时不预加增益。 |
| 158 | `eq31_8` | 0 dB | `eq.bands[7]` | 切入 0 dB | 切入 0 dB | 100 Hz，0 dB | 切入本组时不预加增益。 |
| 159 | `eq31_9` | 0 dB | `eq.bands[8]` | 切入 0 dB | 切入 0 dB | 125 Hz，0 dB | 切入本组时不预加增益。 |
| 160 | `eq31_10` | 0 dB | `eq.bands[9]` | 切入 0 dB | 切入 0 dB | 160 Hz，0 dB | 切入本组时不预加增益。 |
| 161 | `eq31_11` | 0 dB | `eq.bands[10]` | 切入 0 dB | 切入 0 dB | 200 Hz，0 dB | 切入本组时不预加增益。 |
| 162 | `eq31_12` | 0 dB | `eq.bands[11]` | 切入 0 dB | 切入 0 dB | 250 Hz，0 dB | 切入本组时不预加增益。 |
| 163 | `eq31_13` | 0 dB | `eq.bands[12]` | 切入 0 dB | 切入 0 dB | 315 Hz，0 dB | 切入本组时不预加增益。 |
| 164 | `eq31_14` | 0 dB | `eq.bands[13]` | 切入 0 dB | 切入 0 dB | 400 Hz，0 dB | 切入本组时不预加增益。 |
| 165 | `eq31_15` | 0 dB | `eq.bands[14]` | 切入 0 dB | 切入 0 dB | 500 Hz，0 dB | 切入本组时不预加增益。 |
| 166 | `eq31_16` | 0 dB | `eq.bands[15]` | 切入 0 dB | 切入 0 dB | 630 Hz，0 dB | 切入本组时不预加增益。 |
| 167 | `eq31_17` | 0 dB | `eq.bands[16]` | 切入 0 dB | 切入 0 dB | 800 Hz，0 dB | 切入本组时不预加增益。 |
| 168 | `eq31_18` | 0 dB | `eq.bands[17]` | 切入 0 dB | 切入 0 dB | 1000 Hz，0 dB | 切入本组时不预加增益。 |
| 169 | `eq31_19` | 0 dB | `eq.bands[18]` | 切入 0 dB | 切入 0 dB | 1250 Hz，0 dB | 切入本组时不预加增益。 |
| 170 | `eq31_20` | 0 dB | `eq.bands[19]` | 切入 0 dB | 切入 0 dB | 1600 Hz，0 dB | 切入本组时不预加增益。 |
| 171 | `eq31_21` | 0 dB | `eq.bands[20]` | 切入 0 dB | 切入 0 dB | 2000 Hz，0 dB | 切入本组时不预加增益。 |
| 172 | `eq31_22` | 0 dB | `eq.bands[21]` | 切入 0 dB | 切入 0 dB | 2500 Hz，0 dB | 切入本组时不预加增益。 |
| 173 | `eq31_23` | 0 dB | `eq.bands[22]` | 切入 0 dB | 切入 0 dB | 3150 Hz，0 dB | 切入本组时不预加增益。 |
| 174 | `eq31_24` | 0 dB | `eq.bands[23]` | 切入 0 dB | 切入 0 dB | 4000 Hz，0 dB | 切入本组时不预加增益。 |
| 175 | `eq31_25` | 0 dB | `eq.bands[24]` | 切入 0 dB | 切入 0 dB | 5000 Hz，0 dB | 切入本组时不预加增益。 |
| 176 | `eq31_26` | 0 dB | `eq.bands[25]` | 切入 0 dB | 切入 0 dB | 6300 Hz，0 dB | 切入本组时不预加增益。 |
| 177 | `eq31_27` | 0 dB | `eq.bands[26]` | 切入 0 dB | 切入 0 dB | 8000 Hz，0 dB | 切入本组时不预加增益。 |
| 178 | `eq31_28` | 0 dB | `eq.bands[27]` | 切入 0 dB | 切入 0 dB | 10000 Hz，0 dB | 切入本组时不预加增益。 |
| 179 | `eq31_29` | 0 dB | `eq.bands[28]` | 切入 0 dB | 切入 0 dB | 12500 Hz，0 dB | 切入本组时不预加增益。 |
| 180 | `eq31_30` | 0 dB | `eq.bands[29]` | 切入 0 dB | 切入 0 dB | 16000 Hz，0 dB | 切入本组时不预加增益。 |
| 181 | `eq31_31` | 0 dB | `eq.bands[30]` | 切入 0 dB | 切入 0 dB | 20000 Hz，0 dB | 切入本组时不预加增益。 |

### 动态均衡

两端从 3 段开始。第 4–10 段的应用列列出从原始三段依次新增时的值。Windows 预留 10 段，每次新增覆盖频率，前一段达到 20 kHz 后停止。Android 逐段扩展，超过 20 kHz 时钳到上限。第 10 段的 Windows 列因此标为不可新增。插件预留全部十段，只送出已选段数。为避免最后两个节点重叠，第 9 段取 16 kHz。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 59 | `dynamicEqOn` | 关 | `dynamicEq.enable` | 关 | 关 | false | 默认不启动包络检测和滤波。 |
| 182 | `dynamicBands` | 1 [索引 0] → **3 [索引 2]** | `dynamicEq.bandCount` | 3 段 | 3 段 | 索引 2 → 3 段 | 两端都有三个有效起始频段。 |
| 60 | `filterType` | Peak [索引 0] | `dynamicEq.filterTypes[0]` | 0 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 61 | `filterFreq` | 3000 Hz → **60 Hz** | `dynamicEq.freqs[0]` | 60 Hz | 60 Hz | 60 Hz | 保留两端第 1 段中心。 |
| 62 | `filterQ` | 1 | `dynamicEq.qs[0]` | 1 | 1 | Q = 1 | 两端一致，按峰值模式传入。 |
| 63 | `filterGain` | -3 dB → **0 dB** | `dynamicEq.gains[0]` | 0 dB | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 64 | `filterThreshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[0]` | −20 dB | −20 dB | −20 dB | 两端一致，直接传入包络比较器。 |
| 65 | `filterAttack` | 10 ms | `dynamicEq.attacks[0]` | 10 ms | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 66 | `filterRelease` | 100 ms | `dynamicEq.releases[0]` | 100 ms | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |
| 183 | `dyn2Type` | Peak [索引 0] | `dynamicEq.filterTypes[1]` | 0 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 184 | `dyn2Freq` | 80 Hz → **150 Hz** | `dynamicEq.freqs[1]` | 150 Hz | 150 Hz | 150 Hz | 保留两端第 2 段中心。 |
| 185 | `dyn2Q` | 1 | `dynamicEq.qs[1]` | 1 | 1 | Q = 1 | 两端一致，按峰值模式传入。 |
| 186 | `dyn2Gain` | 0 dB | `dynamicEq.gains[1]` | 0 dB | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 187 | `dyn2Threshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[1]` | −20 dB | −20 dB | −20 dB | 两端一致，直接传入包络比较器。 |
| 188 | `dyn2Attack` | 10 ms | `dynamicEq.attacks[1]` | 10 ms | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 189 | `dyn2Release` | 100 ms | `dynamicEq.releases[1]` | 100 ms | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |
| 190 | `dyn3Type` | Peak [索引 0] | `dynamicEq.filterTypes[2]` | 0 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 191 | `dyn3Freq` | 8000 Hz → **400 Hz** | `dynamicEq.freqs[2]` | 400 Hz | 400 Hz | 400 Hz | 保留两端第 3 段中心。 |
| 192 | `dyn3Q` | 1 → **1.5** | `dynamicEq.qs[2]` | 1.5 | 1.5 | Q = 1.5 | 两端一致，按峰值模式传入。 |
| 193 | `dyn3Gain` | 0 dB | `dynamicEq.gains[2]` | 0 dB | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 194 | `dyn3Threshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[2]` | −20 dB | −20 dB | −20 dB | 两端一致，直接传入包络比较器。 |
| 195 | `dyn3Attack` | 10 ms | `dynamicEq.attacks[2]` | 10 ms | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 196 | `dyn3Release` | 100 ms | `dynamicEq.releases[2]` | 100 ms | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |
| 197 | `dyn4Type` | Peak [索引 0] | `dynamicEq.filterTypes[3]` | 0 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 198 | `dyn4Freq` | 500 Hz → **800 Hz** | `dynamicEq.freqs[3]` | 800 Hz | 800 Hz | 800 Hz | 采用两端新增时的倍频值。 |
| 199 | `dyn4Q` | 1 | `dynamicEq.qs[3]` | 1 | 1.5 | Q = 1 | 保留 Windows 的预留值，与 DSP 初始 Q 一致。 |
| 200 | `dyn4Gain` | 0 dB | `dynamicEq.gains[3]` | 0 dB | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 201 | `dyn4Threshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[3]` | −20 dB | −30 dB | −20 dB | 沿用 Windows，与起始三段触发电平一致。 |
| 202 | `dyn4Attack` | 10 ms | `dynamicEq.attacks[3]` | 10 ms | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 203 | `dyn4Release` | 100 ms | `dynamicEq.releases[3]` | 100 ms | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |
| 204 | `dyn5Type` | Peak [索引 0] | `dynamicEq.filterTypes[4]` | 0 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 205 | `dyn5Freq` | 1500 Hz → **1600 Hz** | `dynamicEq.freqs[4]` | 1600 Hz | 1600 Hz | 1600 Hz | 采用两端新增时的倍频值。 |
| 206 | `dyn5Q` | 1 | `dynamicEq.qs[4]` | 1 | 1.5 | Q = 1 | 保留 Windows 的预留值，与 DSP 初始 Q 一致。 |
| 207 | `dyn5Gain` | 0 dB | `dynamicEq.gains[4]` | 0 dB | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 208 | `dyn5Threshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[4]` | −20 dB | −30 dB | −20 dB | 沿用 Windows，与起始三段触发电平一致。 |
| 209 | `dyn5Attack` | 10 ms | `dynamicEq.attacks[4]` | 10 ms | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 210 | `dyn5Release` | 100 ms | `dynamicEq.releases[4]` | 100 ms | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |
| 211 | `dyn6Type` | Peak [索引 0] | `dynamicEq.filterTypes[5]` | 0 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 212 | `dyn6Freq` | 40 Hz → **3200 Hz** | `dynamicEq.freqs[5]` | 3200 Hz | 3200 Hz | 3200 Hz | 采用两端新增时的倍频值。 |
| 213 | `dyn6Q` | 1 | `dynamicEq.qs[5]` | 1 | 1.5 | Q = 1 | 保留 Windows 的预留值，与 DSP 初始 Q 一致。 |
| 214 | `dyn6Gain` | 0 dB | `dynamicEq.gains[5]` | 0 dB | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 215 | `dyn6Threshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[5]` | −20 dB | −30 dB | −20 dB | 沿用 Windows，与起始三段触发电平一致。 |
| 216 | `dyn6Attack` | 10 ms | `dynamicEq.attacks[5]` | 10 ms | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 217 | `dyn6Release` | 100 ms | `dynamicEq.releases[5]` | 100 ms | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |
| 218 | `dyn7Type` | Peak [索引 0] | `dynamicEq.filterTypes[6]` | 0 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 219 | `dyn7Freq` | 160 Hz → **6400 Hz** | `dynamicEq.freqs[6]` | 6400 Hz | 6400 Hz | 6400 Hz | 采用两端新增时的倍频值。 |
| 220 | `dyn7Q` | 1 | `dynamicEq.qs[6]` | 1 | 1.5 | Q = 1 | 保留 Windows 的预留值，与 DSP 初始 Q 一致。 |
| 221 | `dyn7Gain` | 0 dB | `dynamicEq.gains[6]` | 0 dB | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 222 | `dyn7Threshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[6]` | −20 dB | −30 dB | −20 dB | 沿用 Windows，与起始三段触发电平一致。 |
| 223 | `dyn7Attack` | 10 ms | `dynamicEq.attacks[6]` | 10 ms | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 224 | `dyn7Release` | 100 ms | `dynamicEq.releases[6]` | 100 ms | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |
| 225 | `dyn8Type` | Peak [索引 0] | `dynamicEq.filterTypes[7]` | 0 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 226 | `dyn8Freq` | 320 Hz → **12800 Hz** | `dynamicEq.freqs[7]` | 12800 Hz | 12800 Hz | 12800 Hz | 采用两端新增时的倍频值。 |
| 227 | `dyn8Q` | 1 | `dynamicEq.qs[7]` | 1 | 1.5 | Q = 1 | 保留 Windows 的预留值，与 DSP 初始 Q 一致。 |
| 228 | `dyn8Gain` | 0 dB | `dynamicEq.gains[7]` | 0 dB | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 229 | `dyn8Threshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[7]` | −20 dB | −30 dB | −20 dB | 沿用 Windows，与起始三段触发电平一致。 |
| 230 | `dyn8Attack` | 10 ms | `dynamicEq.attacks[7]` | 10 ms | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 231 | `dyn8Release` | 100 ms | `dynamicEq.releases[7]` | 100 ms | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |
| 232 | `dyn9Type` | Peak [索引 0] | `dynamicEq.filterTypes[8]` | 0 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 233 | `dyn9Freq` | 5000 Hz → **16000 Hz** | `dynamicEq.freqs[8]` | 20000 Hz | 20000 Hz | 16000 Hz | 为第 10 段留出独立位置。 |
| 234 | `dyn9Q` | 1 | `dynamicEq.qs[8]` | 1 | 1.5 | Q = 1 | 保留 Windows 的预留值，与 DSP 初始 Q 一致。 |
| 235 | `dyn9Gain` | 0 dB | `dynamicEq.gains[8]` | 0 dB | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 236 | `dyn9Threshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[8]` | −20 dB | −30 dB | −20 dB | 沿用 Windows，与起始三段触发电平一致。 |
| 237 | `dyn9Attack` | 10 ms | `dynamicEq.attacks[8]` | 10 ms | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 238 | `dyn9Release` | 100 ms | `dynamicEq.releases[8]` | 100 ms | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |
| 239 | `dyn10Type` | Peak [索引 0] | `dynamicEq.filterTypes[9]` | 不可新增 | 0 | 0，Peak | 峰值模式便于单独调整该频带。 |
| 240 | `dyn10Freq` | 16000 Hz → **20000 Hz** | `dynamicEq.freqs[9]` | 不可新增 | 20000 Hz | 20000 Hz | 按 Android 上限，和第 9 段分开。 |
| 241 | `dyn10Q` | 1 | `dynamicEq.qs[9]` | 不可新增 | 1.5 | Q = 1 | 保留 Windows 的预留值，与 DSP 初始 Q 一致。 |
| 242 | `dyn10Gain` | 0 dB | `dynamicEq.gains[9]` | 不可新增 | 0 dB | 0 dB | 开启或新增频段不预加提升或衰减。 |
| 243 | `dyn10Threshold` | -24 dB → **-20 dB** | `dynamicEq.thresholds[9]` | 不可新增 | −30 dB | −20 dB | 使用 Windows 预留数组中的 −20 dB，与起始三段一致。 |
| 244 | `dyn10Attack` | 10 ms | `dynamicEq.attacks[9]` | 不可新增 | 10 ms | 10 ms → 0.01 s | DSP 接口收毫秒，内部换秒。与两端及构造值一致。 |
| 245 | `dyn10Release` | 100 ms | `dynamicEq.releases[9]` | 不可新增 | 100 ms | 100 ms → 0.1 s | 沿用两端释放时间，避免在宿主重复换秒。 |

### 压缩器路由与分频

应用固定用五段，Windows 发送分频点数加一，Android 发送频段开关列表的长度。只打开模块而关闭所有频段压缩时，分频器仍在工作。插件保留三段和五段，两套分频点分别保存。三段取五段数组的第 1、3、5 段。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 72 | `triOn` | 关 | `multibandCompressor.enable` | 关 | 关 | false | 默认绕过分频和多段压缩。 |
| 246 | `multiBands` | 3 [索引 0] | `multibandCompressor` | 5 段 | 5 段 | 索引 0 → 3 段 | DSP 初始三段。在 5 kHz 实测三段约 −0.01 dB，五段约 −6.78 dB。 |
| 247 | `independentRatios` | 关 | `宿主独立开关` | 无 | 无 | false，共用 R | 各段比率相同，先联动。独立后各段才读取自己的常规或原始比率。 |
| 76 | `triRatio` | 2:1 | `multibandCompressor.ratios` | 各段 −0.5 | 各段 −0.5 | 2:1 → −0.5 | 应用没有全局比率，取五个手动系数的共同值。 |
| 248 | `split3a` | 200 Hz | `kDefault3BandFreqs[0]` | 无 | 无 | 200 Hz | 采用 MultibandCompressor 的三段分频点。 |
| 249 | `split3b` | 4000 Hz | `kDefault3BandFreqs[1]` | 无 | 无 | 4000 Hz | 采用 MultibandCompressor 的三段分频点。 |
| 250 | `split5a` | 120 Hz | `multibandCompressor.crossovers[0]` | 120 Hz | 120 Hz | 120 Hz | 两端与 DSP 五段分频表相同。 |
| 251 | `split5b` | 500 Hz | `multibandCompressor.crossovers[1]` | 500 Hz | 500 Hz | 500 Hz | 两端与 DSP 五段分频表相同。 |
| 252 | `split5c` | 4000 Hz | `multibandCompressor.crossovers[2]` | 4000 Hz | 4000 Hz | 4000 Hz | 两端与 DSP 五段分频表相同。 |
| 253 | `split5d` | 8000 Hz | `multibandCompressor.crossovers[3]` | 8000 Hz | 8000 Hz | 8000 Hz | 两端与 DSP 五段分频表相同。 |

### FET 压缩

两端应用的自动拐点、补偿、启动、释放和防削波均预设为开。插件按全关要求先用手动参数，自动参数仅在对应模式开启时生效。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 67 | `fetOn` | 关 | `fetCompressor.enable` | 关 | 关 | false | 插件明确关闭压缩，覆盖 DSP 构造器的开启状态。 |
| 68 | `fetThreshold` | -18 dB | `fetCompressor.threshold` | −18 dB | −18 dB | −2.072327 | 两端同值，按自然对数幅度传入。 |
| 69 | `fetRatio` | 3:1 | `fetCompressor.ratio` | −1 | −1 | 3:1 → −0.666667 | −1 对应限幅，改用 3:1 以保留阈上动态。 |
| 70 | `fetAttack` | 8 ms → **20 ms** | `fetCompressor.attack` | 20 ms | 20 ms | 0.02 s | 沿用两端手动启动时间，毫秒除以 1000。 |
| 71 | `fetRelease` | 100 ms → **50 ms** | `fetCompressor.release` | 50 ms | 50 ms | 0.05 s | 沿用两端手动释放时间，毫秒除以 1000。 |
| 263 | `fetMaxAttack` | 80 ms | `fetCompressor.maxAttack` | 80 ms | 80 ms | 0.08 s | 沿用两端自动启动基准时间，毫秒除以 1000。 |
| 264 | `fetMaxRelease` | 500 ms → **100 ms** | `fetCompressor.maxRelease` | 100 ms | 100 ms | 0.1 s | 沿用两端自动释放基准时间，毫秒除以 1000。 |
| 265 | `fetCrest` | 200 ms → **100 ms** | `fetCompressor.crest` | 100 ms | 100 ms | 0.1 s | 沿用两端自动时间的峰均检测时间，毫秒除以 1000。 |
| 256 | `fetKnee` | 4 dB → **0 dB** | `fetCompressor.knee` | 0 dB | 0 dB | 0 | 手动硬拐点，与应用保存值一致，阈值处分段连续。 |
| 257 | `fetKneeAuto` | 关 | `fetCompressor.kneeAuto` | 开 | 开 | false | 自动拐点忽略手动比率。关闭后按 R 压缩。 |
| 262 | `fetKneeMulti` | 2× | `fetCompressor.kneeMulti` | 0 | 0 | 2× | 采用 FET 构造值。0 会使自动拐点宽度始终为零。 |
| 258 | `fetGain` | 0 dB | `fetCompressor.gain` | 0 dB | 0 dB | 0 → 1× | 手动补偿保持单位增益。 |
| 259 | `fetGainAuto` | 关 | `fetCompressor.gainAuto` | 开 | 开 | false | 避免自动补偿抬升弱信号。 |
| 260 | `fetAttackAuto` | 关 | `fetCompressor.attackAuto` | 开 | 开 | false | 采用已设定的手动启动时间。 |
| 261 | `fetReleaseAuto` | 关 | `fetCompressor.releaseAuto` | 开 | 开 | false | 采用已设定的手动释放时间。 |
| 266 | `fetAdapt` | 2.5 s → **2 s** | `fetCompressor.adapt` | 0.5 → 2 s | 0.5 → 2 s | 2 s | 两端用 4 的 0.5 次方，自动补偿或自动拐点用到自适应状态。 |
| 267 | `fetNoClip` | 开 → **关** | `fetCompressor.noClip` | 开 | 开 | false | 按要求关闭，仅自动补偿读取此项。末级限幅独立。 |
| 268 | `fetRaw` | 关 | `宿主原始模式` | 无 | 无 | false | 默认按常规压缩比编辑。 |
| 269 | `fetSlope` | -1 → **-0.67** | `fetCompressor.ratio` | −1 | −1 | −0.67 | 3:1 系数按 0.01 步长就近取值，切换时衰减接近。 |

### 低频压缩

三段和五段模式共用。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 270 | `compLowOn` | 开 → **关** | `multibandCompressor.bandEnables[0]` | 开 | 开 | false | 按全关要求先旁路该段压缩，仍保留该频段的声音。 |
| 73 | `lowThreshold` | -22 dB → **-18 dB** | `multibandCompressor.thresholds[0]` | −18 dB | −18 dB | −2.072327 | 两端同值，按自然对数幅度传入。 |
| 271 | `compLowRatio` | 2:1 | `multibandCompressor.ratios[0]` | −0.5 | −0.5 | 2:1 → −0.5 | 与两端手动比率一致。启用独立比率后生效。 |
| 272 | `compLowAttack` | 10 ms → **1 ms** | `multibandCompressor.attacks[0]` | 1 ms | 1 ms | 0.001 s | 沿用两端手动启动时间，毫秒除以 1000。 |
| 273 | `compLowRelease` | 120 ms → **100 ms** | `multibandCompressor.releases[0]` | 100 ms | 100 ms | 0.1 s | 沿用两端手动释放时间，毫秒除以 1000。 |
| 281 | `compLowMaxAttack` | 80 ms → **44 ms** | `multibandCompressor.maxAttacks[0]` | 44 ms | 44 ms | 0.044 s | 沿用两端自动启动基准时间，毫秒除以 1000。 |
| 282 | `compLowMaxRelease` | 500 ms → **200 ms** | `multibandCompressor.maxReleases[0]` | 200 ms | 200 ms | 0.2 s | 沿用两端自动释放基准时间，毫秒除以 1000。 |
| 283 | `compLowCrest` | 200 ms → **100 ms** | `multibandCompressor.crests[0]` | 100 ms | 100 ms | 0.1 s | 沿用两端自动时间的峰均检测时间，毫秒除以 1000。 |
| 274 | `compLowKnee` | 4 dB → **0 dB** | `multibandCompressor.knees[0]` | 0 dB | 0 dB | 0 | 手动硬拐点，与应用保存值一致，阈值处分段连续。 |
| 275 | `compLowKneeAuto` | 关 | `multibandCompressor.kneeAutos[0]` | 开 | 开 | false | 自动拐点忽略手动比率。关闭后按 R 压缩。 |
| 280 | `compLowKneeMulti` | 2× | `multibandCompressor.kneeMultis[0]` | 0 | 0 | 2× | 采用 FET 构造值。0 会使自动拐点宽度始终为零。 |
| 276 | `compLowGain` | 0 dB | `multibandCompressor.gains[0]` | 0 dB | 0 dB | 0 → 1× | 手动补偿保持单位增益。 |
| 277 | `compLowGainAuto` | 关 | `multibandCompressor.gainAutos[0]` | 开 | 开 | false | 避免自动补偿抬升弱信号。 |
| 278 | `compLowAttackAuto` | 关 | `multibandCompressor.attackAutos[0]` | 开 | 开 | false | 采用已设定的手动启动时间。 |
| 279 | `compLowReleaseAuto` | 关 | `multibandCompressor.releaseAutos[0]` | 开 | 开 | false | 采用已设定的手动释放时间。 |
| 284 | `compLowAdapt` | 2.5 s → **2 s** | `multibandCompressor.adapts[0]` | 0.5 → 2 s | 0.5 → 2 s | 2 s | 两端用 4 的 0.5 次方，自动补偿或自动拐点用到自适应状态。 |
| 285 | `compLowNoClip` | 开 → **关** | `multibandCompressor.noClips[0]` | 开 | 开 | false | 按要求关闭，仅自动补偿读取此项。末级限幅独立。 |
| 286 | `compLowRaw` | 关 | `宿主原始模式` | 无 | 无 | false | 默认按常规压缩比编辑。 |
| 287 | `compLowSlope` | -1 → **-0.5** | `multibandCompressor.ratios[0]` | −0.5 | −0.5 | −0.5 | 独立且原始模式开启时读取，精确对应 2:1。 |

### 中低频压缩

仅五段模式使用。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 288 | `compLowMidOn` | 开 → **关** | `multibandCompressor.bandEnables[1]` | 开 | 开 | false | 按全关要求先旁路该段压缩，仍保留该频段的声音。 |
| 254 | `lowMidThreshold` | -20 dB → **-18 dB** | `multibandCompressor.thresholds[1]` | −18 dB | −18 dB | −2.072327 | 两端同值，按自然对数幅度传入。 |
| 289 | `compLowMidRatio` | 2:1 | `multibandCompressor.ratios[1]` | −0.5 | −0.5 | 2:1 → −0.5 | 与两端手动比率一致。启用独立比率后生效。 |
| 290 | `compLowMidAttack` | 10 ms → **1 ms** | `multibandCompressor.attacks[1]` | 1 ms | 1 ms | 0.001 s | 沿用两端手动启动时间，毫秒除以 1000。 |
| 291 | `compLowMidRelease` | 120 ms → **100 ms** | `multibandCompressor.releases[1]` | 100 ms | 100 ms | 0.1 s | 沿用两端手动释放时间，毫秒除以 1000。 |
| 299 | `compLowMidMaxAttack` | 80 ms → **44 ms** | `multibandCompressor.maxAttacks[1]` | 44 ms | 44 ms | 0.044 s | 沿用两端自动启动基准时间，毫秒除以 1000。 |
| 300 | `compLowMidMaxRelease` | 500 ms → **200 ms** | `multibandCompressor.maxReleases[1]` | 200 ms | 200 ms | 0.2 s | 沿用两端自动释放基准时间，毫秒除以 1000。 |
| 301 | `compLowMidCrest` | 200 ms → **100 ms** | `multibandCompressor.crests[1]` | 100 ms | 100 ms | 0.1 s | 沿用两端自动时间的峰均检测时间，毫秒除以 1000。 |
| 292 | `compLowMidKnee` | 4 dB → **0 dB** | `multibandCompressor.knees[1]` | 0 dB | 0 dB | 0 | 手动硬拐点，与应用保存值一致，阈值处分段连续。 |
| 293 | `compLowMidKneeAuto` | 关 | `multibandCompressor.kneeAutos[1]` | 开 | 开 | false | 自动拐点忽略手动比率。关闭后按 R 压缩。 |
| 298 | `compLowMidKneeMulti` | 2× | `multibandCompressor.kneeMultis[1]` | 0 | 0 | 2× | 采用 FET 构造值。0 会使自动拐点宽度始终为零。 |
| 294 | `compLowMidGain` | 0 dB | `multibandCompressor.gains[1]` | 0 dB | 0 dB | 0 → 1× | 手动补偿保持单位增益。 |
| 295 | `compLowMidGainAuto` | 关 | `multibandCompressor.gainAutos[1]` | 开 | 开 | false | 避免自动补偿抬升弱信号。 |
| 296 | `compLowMidAttackAuto` | 关 | `multibandCompressor.attackAutos[1]` | 开 | 开 | false | 采用已设定的手动启动时间。 |
| 297 | `compLowMidReleaseAuto` | 关 | `multibandCompressor.releaseAutos[1]` | 开 | 开 | false | 采用已设定的手动释放时间。 |
| 302 | `compLowMidAdapt` | 2.5 s → **2 s** | `multibandCompressor.adapts[1]` | 0.5 → 2 s | 0.5 → 2 s | 2 s | 两端用 4 的 0.5 次方，自动补偿或自动拐点用到自适应状态。 |
| 303 | `compLowMidNoClip` | 开 → **关** | `multibandCompressor.noClips[1]` | 开 | 开 | false | 按要求关闭，仅自动补偿读取此项。末级限幅独立。 |
| 304 | `compLowMidRaw` | 关 | `宿主原始模式` | 无 | 无 | false | 默认按常规压缩比编辑。 |
| 305 | `compLowMidSlope` | -1 → **-0.5** | `multibandCompressor.ratios[1]` | −0.5 | −0.5 | −0.5 | 独立且原始模式开启时读取，精确对应 2:1。 |

### 中频压缩

三段和五段模式共用。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 306 | `compMidOn` | 开 → **关** | `multibandCompressor.bandEnables[2]` | 开 | 开 | false | 按全关要求先旁路该段压缩，仍保留该频段的声音。 |
| 74 | `midThreshold` | -18 dB | `multibandCompressor.thresholds[2]` | −18 dB | −18 dB | −2.072327 | 两端同值，按自然对数幅度传入。 |
| 307 | `compMidRatio` | 2:1 | `multibandCompressor.ratios[2]` | −0.5 | −0.5 | 2:1 → −0.5 | 与两端手动比率一致。启用独立比率后生效。 |
| 308 | `compMidAttack` | 10 ms → **1 ms** | `multibandCompressor.attacks[2]` | 1 ms | 1 ms | 0.001 s | 沿用两端手动启动时间，毫秒除以 1000。 |
| 309 | `compMidRelease` | 120 ms → **100 ms** | `multibandCompressor.releases[2]` | 100 ms | 100 ms | 0.1 s | 沿用两端手动释放时间，毫秒除以 1000。 |
| 317 | `compMidMaxAttack` | 80 ms → **44 ms** | `multibandCompressor.maxAttacks[2]` | 44 ms | 44 ms | 0.044 s | 沿用两端自动启动基准时间，毫秒除以 1000。 |
| 318 | `compMidMaxRelease` | 500 ms → **200 ms** | `multibandCompressor.maxReleases[2]` | 200 ms | 200 ms | 0.2 s | 沿用两端自动释放基准时间，毫秒除以 1000。 |
| 319 | `compMidCrest` | 200 ms → **100 ms** | `multibandCompressor.crests[2]` | 100 ms | 100 ms | 0.1 s | 沿用两端自动时间的峰均检测时间，毫秒除以 1000。 |
| 310 | `compMidKnee` | 4 dB → **0 dB** | `multibandCompressor.knees[2]` | 0 dB | 0 dB | 0 | 手动硬拐点，与应用保存值一致，阈值处分段连续。 |
| 311 | `compMidKneeAuto` | 关 | `multibandCompressor.kneeAutos[2]` | 开 | 开 | false | 自动拐点忽略手动比率。关闭后按 R 压缩。 |
| 316 | `compMidKneeMulti` | 2× | `multibandCompressor.kneeMultis[2]` | 0 | 0 | 2× | 采用 FET 构造值。0 会使自动拐点宽度始终为零。 |
| 312 | `compMidGain` | 0 dB | `multibandCompressor.gains[2]` | 0 dB | 0 dB | 0 → 1× | 手动补偿保持单位增益。 |
| 313 | `compMidGainAuto` | 关 | `multibandCompressor.gainAutos[2]` | 开 | 开 | false | 避免自动补偿抬升弱信号。 |
| 314 | `compMidAttackAuto` | 关 | `multibandCompressor.attackAutos[2]` | 开 | 开 | false | 采用已设定的手动启动时间。 |
| 315 | `compMidReleaseAuto` | 关 | `multibandCompressor.releaseAutos[2]` | 开 | 开 | false | 采用已设定的手动释放时间。 |
| 320 | `compMidAdapt` | 2.5 s → **2 s** | `multibandCompressor.adapts[2]` | 0.5 → 2 s | 0.5 → 2 s | 2 s | 两端用 4 的 0.5 次方，自动补偿或自动拐点用到自适应状态。 |
| 321 | `compMidNoClip` | 开 → **关** | `multibandCompressor.noClips[2]` | 开 | 开 | false | 按要求关闭，仅自动补偿读取此项。末级限幅独立。 |
| 322 | `compMidRaw` | 关 | `宿主原始模式` | 无 | 无 | false | 默认按常规压缩比编辑。 |
| 323 | `compMidSlope` | -1 → **-0.5** | `multibandCompressor.ratios[2]` | −0.5 | −0.5 | −0.5 | 独立且原始模式开启时读取，精确对应 2:1。 |

### 中高频压缩

仅五段模式使用。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 324 | `compHighMidOn` | 开 → **关** | `multibandCompressor.bandEnables[3]` | 开 | 开 | false | 按全关要求先旁路该段压缩，仍保留该频段的声音。 |
| 255 | `highMidThreshold` | -18 dB | `multibandCompressor.thresholds[3]` | −18 dB | −18 dB | −2.072327 | 两端同值，按自然对数幅度传入。 |
| 325 | `compHighMidRatio` | 2:1 | `multibandCompressor.ratios[3]` | −0.5 | −0.5 | 2:1 → −0.5 | 与两端手动比率一致。启用独立比率后生效。 |
| 326 | `compHighMidAttack` | 10 ms → **1 ms** | `multibandCompressor.attacks[3]` | 1 ms | 1 ms | 0.001 s | 沿用两端手动启动时间，毫秒除以 1000。 |
| 327 | `compHighMidRelease` | 120 ms → **100 ms** | `multibandCompressor.releases[3]` | 100 ms | 100 ms | 0.1 s | 沿用两端手动释放时间，毫秒除以 1000。 |
| 335 | `compHighMidMaxAttack` | 80 ms → **44 ms** | `multibandCompressor.maxAttacks[3]` | 44 ms | 44 ms | 0.044 s | 沿用两端自动启动基准时间，毫秒除以 1000。 |
| 336 | `compHighMidMaxRelease` | 500 ms → **200 ms** | `multibandCompressor.maxReleases[3]` | 200 ms | 200 ms | 0.2 s | 沿用两端自动释放基准时间，毫秒除以 1000。 |
| 337 | `compHighMidCrest` | 200 ms → **100 ms** | `multibandCompressor.crests[3]` | 100 ms | 100 ms | 0.1 s | 沿用两端自动时间的峰均检测时间，毫秒除以 1000。 |
| 328 | `compHighMidKnee` | 4 dB → **0 dB** | `multibandCompressor.knees[3]` | 0 dB | 0 dB | 0 | 手动硬拐点，与应用保存值一致，阈值处分段连续。 |
| 329 | `compHighMidKneeAuto` | 关 | `multibandCompressor.kneeAutos[3]` | 开 | 开 | false | 自动拐点忽略手动比率。关闭后按 R 压缩。 |
| 334 | `compHighMidKneeMulti` | 2× | `multibandCompressor.kneeMultis[3]` | 0 | 0 | 2× | 采用 FET 构造值。0 会使自动拐点宽度始终为零。 |
| 330 | `compHighMidGain` | 0 dB | `multibandCompressor.gains[3]` | 0 dB | 0 dB | 0 → 1× | 手动补偿保持单位增益。 |
| 331 | `compHighMidGainAuto` | 关 | `multibandCompressor.gainAutos[3]` | 开 | 开 | false | 避免自动补偿抬升弱信号。 |
| 332 | `compHighMidAttackAuto` | 关 | `multibandCompressor.attackAutos[3]` | 开 | 开 | false | 采用已设定的手动启动时间。 |
| 333 | `compHighMidReleaseAuto` | 关 | `multibandCompressor.releaseAutos[3]` | 开 | 开 | false | 采用已设定的手动释放时间。 |
| 338 | `compHighMidAdapt` | 2.5 s → **2 s** | `multibandCompressor.adapts[3]` | 0.5 → 2 s | 0.5 → 2 s | 2 s | 两端用 4 的 0.5 次方，自动补偿或自动拐点用到自适应状态。 |
| 339 | `compHighMidNoClip` | 开 → **关** | `multibandCompressor.noClips[3]` | 开 | 开 | false | 按要求关闭，仅自动补偿读取此项。末级限幅独立。 |
| 340 | `compHighMidRaw` | 关 | `宿主原始模式` | 无 | 无 | false | 默认按常规压缩比编辑。 |
| 341 | `compHighMidSlope` | -1 → **-0.5** | `multibandCompressor.ratios[3]` | −0.5 | −0.5 | −0.5 | 独立且原始模式开启时读取，精确对应 2:1。 |

### 高频压缩

三段和五段模式共用。

| 序号 | 参数 ID | 插件默认 | 应用字段或依据 | Windows | Android | 处理值 | 取舍理由 |
| ---: | --- | --- | --- | --- | --- | --- | --- |
| 342 | `compHighOn` | 开 → **关** | `multibandCompressor.bandEnables[4]` | 开 | 开 | false | 按全关要求先旁路该段压缩，仍保留该频段的声音。 |
| 75 | `highThreshold` | -20 dB → **-18 dB** | `multibandCompressor.thresholds[4]` | −18 dB | −18 dB | −2.072327 | 两端同值，按自然对数幅度传入。 |
| 343 | `compHighRatio` | 2:1 | `multibandCompressor.ratios[4]` | −0.5 | −0.5 | 2:1 → −0.5 | 与两端手动比率一致。启用独立比率后生效。 |
| 344 | `compHighAttack` | 10 ms → **1 ms** | `multibandCompressor.attacks[4]` | 1 ms | 1 ms | 0.001 s | 沿用两端手动启动时间，毫秒除以 1000。 |
| 345 | `compHighRelease` | 120 ms → **100 ms** | `multibandCompressor.releases[4]` | 100 ms | 100 ms | 0.1 s | 沿用两端手动释放时间，毫秒除以 1000。 |
| 353 | `compHighMaxAttack` | 80 ms → **44 ms** | `multibandCompressor.maxAttacks[4]` | 44 ms | 44 ms | 0.044 s | 沿用两端自动启动基准时间，毫秒除以 1000。 |
| 354 | `compHighMaxRelease` | 500 ms → **200 ms** | `multibandCompressor.maxReleases[4]` | 200 ms | 200 ms | 0.2 s | 沿用两端自动释放基准时间，毫秒除以 1000。 |
| 355 | `compHighCrest` | 200 ms → **100 ms** | `multibandCompressor.crests[4]` | 100 ms | 100 ms | 0.1 s | 沿用两端自动时间的峰均检测时间，毫秒除以 1000。 |
| 346 | `compHighKnee` | 4 dB → **0 dB** | `multibandCompressor.knees[4]` | 0 dB | 0 dB | 0 | 手动硬拐点，与应用保存值一致，阈值处分段连续。 |
| 347 | `compHighKneeAuto` | 关 | `multibandCompressor.kneeAutos[4]` | 开 | 开 | false | 自动拐点忽略手动比率。关闭后按 R 压缩。 |
| 352 | `compHighKneeMulti` | 2× | `multibandCompressor.kneeMultis[4]` | 0 | 0 | 2× | 采用 FET 构造值。0 会使自动拐点宽度始终为零。 |
| 348 | `compHighGain` | 0 dB | `multibandCompressor.gains[4]` | 0 dB | 0 dB | 0 → 1× | 手动补偿保持单位增益。 |
| 349 | `compHighGainAuto` | 关 | `multibandCompressor.gainAutos[4]` | 开 | 开 | false | 避免自动补偿抬升弱信号。 |
| 350 | `compHighAttackAuto` | 关 | `multibandCompressor.attackAutos[4]` | 开 | 开 | false | 采用已设定的手动启动时间。 |
| 351 | `compHighReleaseAuto` | 关 | `multibandCompressor.releaseAutos[4]` | 开 | 开 | false | 采用已设定的手动释放时间。 |
| 356 | `compHighAdapt` | 2.5 s → **2 s** | `multibandCompressor.adapts[4]` | 0.5 → 2 s | 0.5 → 2 s | 2 s | 两端用 4 的 0.5 次方，自动补偿或自动拐点用到自适应状态。 |
| 357 | `compHighNoClip` | 开 → **关** | `multibandCompressor.noClips[4]` | 开 | 开 | false | 按要求关闭，仅自动补偿读取此项。末级限幅独立。 |
| 358 | `compHighRaw` | 关 | `宿主原始模式` | 无 | 无 | false | 默认按常规压缩比编辑。 |
| 359 | `compHighSlope` | -1 → **-0.5** | `multibandCompressor.ratios[4]` | −0.5 | −0.5 | −0.5 | 独立且原始模式开启时读取，精确对应 2:1。 |
