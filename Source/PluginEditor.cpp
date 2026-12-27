#include "PluginEditor.h"
#include "Localisation.h"
#include "Artwork.h"

namespace
{
constexpr int defaultWidth = 824;
constexpr int defaultHeight = 612;
constexpr int headerHeight = 64;
constexpr int gap = 12;
constexpr int rowHeight = 36;
constexpr int filePadHeight = 66;
constexpr int dialRowHeight = 135;
constexpr int curveHeight = 230; // EQ / DynEQ 频响图
constexpr int stripHeight = 60;  // MBC 分频条
constexpr int siViewHeight = 200; // 立体声声像器场视图
constexpr int grMeterHeight = 30; // FET / 限幅器增益衰减量表

// 分类页签，按顺序。数量必须与头文件里的 numPages 一致。
const char* pageKeys[] = { "tabIn", "tabEq", "tabStage", "tabDynamics",
    "tabTone", "tabOutput" };
static_assert(sizeof(pageKeys) / sizeof(pageKeys[0]) == ViPER4HostAudioProcessorEditor::numPages);

// 以编辑用途组织界面，各页卡片按下面的创建顺序排列。
enum Page { inputPage, eqPage, stagePage, dynamicsPage, tonePage, outputPage };

std::vector<juce::String> compressorParams(bool multiband)
{
    std::vector<juce::String> ids;
    if (multiband)
        ids = { "mbcEnable", "mbcBandCount", "mbc1Enable" };
    else
        ids = { "fetEnable" };
    const juce::String prefix = multiband ? "mbc1" : "fet";
    for (const char* suffix : { "Threshold", "Ratio", "KneeAuto", "Knee", "KneeMulti",
             "GainAuto", "Gain", "NoClip", "AttackAuto", "Attack", "MaxAttack",
             "ReleaseAuto", "Release", "MaxRelease", "Crest", "Adapt" })
        ids.push_back(prefix + suffix);
    return ids;
}

// 分频段参数（mbc3Threshold、de7Freq）按角色在所有频段间共用一个标签键：
// mbcN* -> mbcBand*，deN* -> deBand*。
juce::String labelKey(const juce::String& paramId)
{
    const bool isMbc = paramId.startsWith("mbc");
    const bool isDe = paramId.startsWith("de");
    const int prefixLen = isMbc ? 3 : 2;
    if ((isMbc || isDe) && paramId.length() > prefixLen
        && juce::CharacterFunctions::isDigit(paramId[prefixLen]))
    {
        int i = prefixLen;
        while (i < paramId.length() && juce::CharacterFunctions::isDigit(paramId[i]))
            ++i;
        return (isMbc ? "mbcBand" : "deBand") + paramId.substring(i);
    }
    return paramId;
}

} // namespace

ViPER4HostAudioProcessorEditor::ViPER4HostAudioProcessorEditor(ViPER4HostAudioProcessor& processor)
    : AudioProcessorEditor(&processor), processor_(processor)
{
    setLookAndFeel(&lookAndFeel_);

    // 内容容器必须先挂到带主题的编辑器再创建分组:滑块数值框是
    // setTextBoxStyle 时向"当时的 LookAndFeel"要的(createSliderTextBox),
    // 没挂树时拿到的是默认 LnF,主题的圆角数值框/字号全应用不上。
    content_.setSize(defaultWidth, 0);
    viewport_.setViewedComponent(&content_, false);
    viewport_.setScrollBarsShown(true, false);
    viewport_.setScrollBarThickness(10);
    content_.addAndMakeVisible(scope_);
    scope_.onClick = [this] { resized(); };
    mascot_ = juce::Drawable::createFromImageData(ViperArtwork::DJ_svg, ViperArtwork::DJ_svgSize);
    bypass_.setClickingTogglesState(true);
    bypassAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor_.getParametersState(), "bypass", bypass_);
    addAndMakeVisible(bypass_);
    addAndMakeVisible(viewport_);

    // 频谱分析器初始化：长短两个 Hann 窗 + 静音初始频谱。
    const auto initHann = [](auto& h) {
        for (size_t i = 0; i < h.size(); ++i)
            h[i] = 0.5f - 0.5f * std::cos(2.0f * juce::MathConstants<float>::pi
                * (float) i / (float) (h.size() - 1));
    };
    initHann(hann_);
    initHann(hannLong_);
    spectrumDb_.fill(-96.0f);

    addGroup(inputPage, "groupConv", { "convEnable", "convCrossChannel" });
    addGroup(inputPage, "groupDdc", { "ddcEnable" });
    addGroup(inputPage, "groupCure", { "cureEnable", "curePreset" });

    {
        auto& pg = *addGroup(eqPage, "groupEq", { "eqEnable", "eqBandCount" });
        pg.curve = std::make_unique<v4h::EqCurve>(
            processor_.getParametersState(), v4h::EqCurve::Mode::Graphic);
        pg.curve->setSpectrum(spectrumDb_.data());
        pg.group.addAndMakeVisible(*pg.curve);
    }

    {
        auto& pg = *addGroup(eqPage, "groupDe", { "deEnable", "deBandCount",
            "de1Freq", "de1Q", "de1Gain", "de1Threshold", "de1Attack", "de1Release", "de1Type" });
        pg.curve = std::make_unique<v4h::EqCurve>(
            processor_.getParametersState(), v4h::EqCurve::Mode::Dynamic);
        pg.curve->setSpectrum(spectrumDb_.data());
        pg.curve->setLiveGains(deGainDb_);
        pg.group.addAndMakeVisible(*pg.curve);
        addBandSelector(pg, 10);
    }
    addGroup(eqPage, "groupSpecExt", { "specExtEnable", "specExtStrength", "specExtExciter" });

    addGroup(stagePage, "groupVHE", { "vheEnable", "vheQuality" });
    addGroup(stagePage, "groupField", { "fieldEnable", "fieldWidening", "fieldMidImage", "fieldDepth" });
    addGroup(stagePage, "groupSi", { "siEnable" });
    groups_.back()->siView = std::make_unique<v4h::SiView>(processor_.getParametersState());
    groups_.back()->group.addAndMakeVisible(*groups_.back()->siView);
    addGroup(stagePage, "groupDiff", { "diffEnable", "diffDelay", "diffReverse", "diffMix", "diffLpCutoff" });
    addGroup(stagePage, "groupReverb", { "reverbEnable", "reverbRoomSize", "reverbWidth", "reverbDamp",
        "reverbWet", "reverbDry" });

    addGroup(dynamicsPage, "groupAGC", { "pgcEnable", "pgcStrength", "pgcMaxGain", "pgcOutputThreshold" });
    {
        auto& pg = *addGroup(dynamicsPage, "groupMbc", compressorParams(true));
        pg.strip = std::make_unique<v4h::XoverStrip>(processor_.getParametersState());
        pg.strip->setBandGrDb(mbcGrDb_);
        pg.group.addAndMakeVisible(*pg.strip);
        addBandSelector(pg, 5);
    }

    addGroup(dynamicsPage, "groupFet", compressorParams(false));
    groups_.back()->grMeter = std::make_unique<v4h::GrMeter>(); // FET 压缩器 GR
    groups_.back()->group.addAndMakeVisible(*groups_.back()->grMeter);
    addGroup(dynamicsPage, "groupDs", { "dsEnable", "dsXLow", "dsXHigh", "dsYLow", "dsYHigh",
        "dsSideGainLow", "dsSideGainHigh", "dsStrength" });

    addGroup(tonePage, "groupBass", { "bassEnable", "bassMode", "bassFreq", "bassGain", "bassAntiPop" });
    addGroup(tonePage, "groupBassMono", { "bassMonoEnable", "bassMonoMode", "bassMonoFreq",
        "bassMonoGain", "bassMonoAntiPop" });
    addGroup(tonePage, "groupPsyBass", { "pBassEnable", "pBassCutoff", "pBassIntensity",
        "pBassHarmonicOrder", "pBassOriginalLevel" });
    addGroup(tonePage, "groupClarity", { "clarityEnable", "clarityMode", "clarityGain" });
    addGroup(tonePage, "groupTube", { "tubeEnable", "tubeModel", "tubeDrive", "tubeMix" });
    addGroup(tonePage, "groupAx", { "axEnable", "axMode" });

    addGroup(outputPage, "groupMaster", { "limiterThreshold", "limiterVolume", "limiterPan" });
    groups_.back()->grMeter = std::make_unique<v4h::GrMeter>(); // 输出限幅器 GR
    groups_.back()->group.addAndMakeVisible(*groups_.back()->grMeter);
    addGroup(outputPage, "groupLufs", { "lufsEnable", "lufsTarget", "lufsMaxGain", "lufsSpeed" });
    addGroup(outputPage, "groupSpk", { "spkEnable" });

    // 先完成所有子控件，再同步一次宿主参数和初始展开状态。
    for (auto& pg : groups_)
        if (pg->enableAttachment != nullptr)
            pg->enableAttachment->sendInitialUpdate();

    // 三个监听器共用一次初始化，避免重复创建频段绑定。
    for (const char* id : { "eqBandCount", "deBandCount", "mbcBandCount" })
    {
        bandCountAttachments_.push_back(std::make_unique<juce::ParameterAttachment>(
            *processor_.getParametersState().getParameter(id),
            [this](float) { updateBands(); }, nullptr));
    }
    updateBands();

    for (const auto& option : v4h::localisation::availableLanguages())
        languageBox_.addItem(option.displayName, static_cast<int>(languageBox_.getNumItems()) + 1);
    languageBox_.onChange = [this] { selectLanguage(); };

    // 预设与 A/B 对比：槽位状态放在处理器里（随 DAW 工程一起保存），
    // 活动槽位取恢复出来的状态。
    for (int s = 0; s < 2; ++s)
    {
        abButtons_[s].setButtonText(s == 0 ? "A" : "B");
        abButtons_[s].setClickingTogglesState(true);
        abButtons_[s].setRadioGroupId(2);
        abButtons_[s].onClick = [this, s] {
            if (abButtons_[s].getToggleState())
            {
                processor_.activateAbSlot(s);
                refreshFileStatuses();
            }
        };
        addAndMakeVisible(abButtons_[s]);
    }
    abButtons_[processor_.activeAbSlot].setToggleState(true, juce::dontSendNotification);
    abCopy_.onClick = [this] {
        // 拷到另一侧（MANUAL 的语义）。拷进当前槽位没意义——切换时
        // activateAbSlot 本来就会把当前状态存回活动槽位。
        processor_.abSlots[1 - processor_.activeAbSlot]
            = processor_.getParametersState().copyState();
    };
    addAndMakeVisible(abCopy_);
    presetButton_.onClick = [this] { openPresetMenu(); };
    addAndMakeVisible(presetButton_);
    refreshPresetList();

    for (int i = 0; i < numPages; ++i)
    {
        pageButtons_[i].category = i;
        pageButtons_[i].setClickingTogglesState(true);
        pageButtons_[i].setRadioGroupId(1);
        pageButtons_[i].onClick = [this, i] {
            if (!pageButtons_[i].getToggleState())
                return;
            if (currentPage_ == i)
            {
                viewport_.setViewPosition(0, 0);
                return;
            }
            scrollY_[(size_t) currentPage_] = viewport_.getViewPositionY();
            currentPage_ = i;
            resized();
            viewport_.setViewPosition(0, scrollY_[(size_t) i]);
        };
        addAndMakeVisible(pageButtons_[i]);
    }
    pageButtons_[0].setToggleState(true, juce::dontSendNotification);
    refreshTabDots();

    // viewport/content 已在构造函数开头挂树(滑块数值框依赖它)。
    addAndMakeVisible(languageBox_);
    setResizable(true, false);
    setResizeLimits(690, 240, 1920, 2160);
    // 恢复记住的窗口尺寸（由定时器在用户停止拖拽边框约 1 秒后保存）。
    auto& uiState = processor_.getParametersState().state;
    setSize(
        juce::jlimit(690, 1920, (int) uiState.getProperty("uiWidth", defaultWidth)),
        juce::jlimit(240, 2160, (int) uiState.getProperty("uiHeight", defaultHeight)));
    savedSize_ = { getWidth(), getHeight() };

    const auto language = v4h::localisation::normaliseLanguageCode(processor_.getUiLanguage());
    juce::StringArray codes;
    for (const auto& option : v4h::localisation::availableLanguages())
        codes.add(option.code);
    languageBox_.setSelectedId(codes.indexOf(language) + 1, juce::dontSendNotification);
    relabelAll(language);
    startTimerHz(60);
}

void ViPER4HostAudioProcessorEditor::selectLanguage()
{
    const auto& languages = v4h::localisation::availableLanguages();
    const auto& code = languages[static_cast<size_t>(languageBox_.getSelectedId() - 1)].code;
    processor_.setUiLanguage(code);
    relabelAll(code);
}

ViPER4HostAudioProcessorEditor::~ViPER4HostAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

// --- 电平 / 频谱 -----------------------------------------------------------

void ViPER4HostAudioProcessorEditor::timerCallback()
{
    // 窗口没上屏（编辑器被宿主隐藏等）时不跑 FFT 和重绘，省后台 CPU。
    if (!isShowing())
        return;

    pullMetersAndSpectrum();

    // 窗口尺寸稳定约 1 秒后持久化。
    const std::array<int, 2> size = { getWidth(), getHeight() };
    if (size != savedSize_)
    {
        savedSize_ = size;
        resizeIdleTicks_ = 0;
    }
    else if (resizeIdleTicks_ >= 0 && ++resizeIdleTicks_ >= 60)
    {
        auto& uiState = processor_.getParametersState().state;
        uiState.setProperty("uiWidth", size[0], nullptr);
        uiState.setProperty("uiHeight", size[1], nullptr);
        resizeIdleTicks_ = -1;
    }
}

void ViPER4HostAudioProcessorEditor::pullMetersAndSpectrum()
{
    auto& m = processor_.meters_;
    const auto isOn = [this](const char* id) {
        auto* p = processor_.getParametersState().getParameter(id);
        return p != nullptr && p->getValue() > 0.5f;
    };
    // 拉取顺便记录电平是否变化：空闲（暂停/静音、GR 归零后）时省掉无谓重绘。
    const float fetGr = isOn("fetEnable") ? m.fetGrDb.load() : 0.0f;
    const float limGr = m.limiterGrDb.load();
    bool grChanged = fetGr != fetGrPrev_ || limGr != limGrPrev_;
    fetGrPrev_ = fetGr;
    limGrPrev_ = limGr;
    const bool mbcOn = isOn("mbcEnable");
    for (int b = 0; b < 5; ++b)
    {
        const float v = mbcOn ? m.mbcGrDb[(size_t) b].load() : 0.0f;
        grChanged = grChanged || v != mbcGrDb_[b];
        mbcGrDb_[b] = v;
    }
    for (int b = 0; b < 10; ++b)
    {
        const float v = isOn("deEnable") ? m.deGainDb[(size_t) b].load() : 0.0f;
        grChanged = grChanged || v != deGainDb_[b];
        deGainDb_[b] = v;
    }

    // 频谱：多分辨率 FFT。低频带用 8192 点长窗（5.9 Hz 分辨率，20 Hz 附近
    // 才能对齐调节点），高频带用 2048 点短窗（瞬态不糊）。带内取 bin 最大
    // 值；没有 bin 覆盖的窄带按 log 频率在相邻 bin 间插值；最后跨带 1-2-1
    // 平滑，去掉低频阶梯和高频毛刺。
    auto& fifo = processor_.spectrumFifo_;
    constexpr int fftLong = 8192, fftShort = 2048;
    constexpr double crossHz = 400.0; // 低于此频率用长窗
    const bool hadSamples = fifo.getNumReady() > 0;
    if (hadSamples)
        lastAudioMs_ = juce::Time::getMillisecondCounter();
    // 滑动窗：每帧把 FIFO 里新到的样本全部取走追加到窗尾（攒够 8192 才
    // 跑一次的话，48 kHz 下频谱只有约 5 fps，看着卡）。
    if (processor_.getSampleRate() > 0.0)
    {
        const auto append = [&](const float* src, int size) {
            size = juce::jmin(size, fftLong);
            if (size <= 0)
                return;
            const int overflow = juce::jmax(0, windowFill_ + size - fftLong);
            if (overflow > 0)
            {
                std::copy(window_.begin() + overflow, window_.begin() + windowFill_,
                    window_.begin());
                windowFill_ -= overflow;
            }
            std::copy_n(src, size, window_.begin() + windowFill_);
            windowFill_ += size;
        };
        while (fifo.getNumReady() > 0)
        {
            int start1, size1, start2, size2;
            fifo.prepareToRead(fifo.getNumReady(), start1, size1, start2, size2);
            if (size1 + size2 <= 0)
                break;
            if (size1 > 0)
                append(processor_.spectrumBuffer_ + start1, size1);
            if (size2 > 0)
                append(processor_.spectrumBuffer_ + start2, size2);
            fifo.finishedRead(size1 + size2);
        }
    }
    // 收起频谱或滚出视口时仍排空 FIFO，但跳过两次 FFT。
    const auto visibleArea = viewport_.getViewArea();
    const bool needSpectrum = (scope_.isVisible() && scope_.getToggleState()
        && visibleArea.intersects(scope_.getBounds()))
        || std::any_of(groups_.begin(), groups_.end(), [&visibleArea](const auto& pg) {
            return pg->curve && pg->group.isVisible() && pg->curve->isVisible()
                && visibleArea.intersects(pg->curve->getBounds() + pg->group.getPosition());
        });

    bool spectrumChanged = false;
    if (!hadSamples && windowFill_ > 0 && juce::Time::getMillisecondCounter() - lastAudioMs_ > 300)
    {
        // 部分宿主停止播放后不再送静音块，旧频谱不能一直停在最后一帧。
        windowFill_ = 0;
        spectrumDb_.fill(-96.0f);
        spectrumChanged = true;
    }
    if (hadSamples && needSpectrum && windowFill_ >= fftLong && processor_.getSampleRate() > 0.0)
    {
        const double fs = processor_.getSampleRate();

        // 把两个窗各自 FFT 出的可用 bin 收成 (log2 f, dB) 点列。
        struct SpecPt { double logf; float db; };
        constexpr int kMaxPts = 1280; // 短窗最多 1023 个 bin + 长窗约 70 个
        std::array<SpecPt, kMaxPts> pts{};
        int nPts = 0;
        const auto collect = [&](const float* spec, int fftN, double fFrom, double fTo) {
            const int nBins = fftN / 2;
            const double binHz = fs / fftN;
            const int b0 = juce::jlimit(1, nBins - 1, (int) std::ceil(14.0 / binHz));
            const int b1 = juce::jlimit(b0, nBins - 1, (int) (fTo / binHz));
            for (int b = b0; b <= b1; ++b)
            {
                if (nPts >= kMaxPts || b * binHz < fFrom)
                    continue;
                const float mag = std::hypot(spec[(size_t) (2 * b)], spec[(size_t) (2 * b + 1)]);
                pts[(size_t) nPts++] = { std::log2((double) b * binHz),
                    juce::jlimit(-120.0f, 12.0f,
                        20.0f * std::log10(mag / (float) (fftN / 4) + 1e-6f)) };
            }
        };
        // 长窗在 fftSamples_ 上原地变换（JUCE 实数变换要 2N 个浮点）；
        // 短窗要的时域样本先拷走。
        std::copy(window_.begin(), window_.end(), fftSamples_.begin());
        for (int i = 0; i < fftShort; ++i)
            fftShortBuf_[(size_t) i] = window_[(size_t) (fftLong - fftShort + i)];
        for (int i = 0; i < fftLong; ++i)
            fftSamples_[(size_t) i] *= hannLong_[(size_t) i];
        fftLong_.performRealOnlyForwardTransform(fftSamples_.data());
        collect(fftSamples_.data(), fftLong, 0.0, crossHz);
        for (int i = 0; i < fftShort; ++i)
            fftShortBuf_[(size_t) i] *= hann_[(size_t) i];
        fft_.performRealOnlyForwardTransform(fftShortBuf_.data());
        collect(fftShortBuf_.data(), fftShort, crossHz, fs * 0.5);

        // 128 个对数频带：带内有 bin 取最大值；没有则按 log 频率在相邻 bin
        // 间线性插值（低频 bin 稀疏，画成 0 会在左侧留一堵 -96 的悬崖）。
        std::array<float, v4h::EqCurve::kSpectrumPoints> fresh{};
        int p = 0;
        for (int i = 0; i < v4h::EqCurve::kSpectrumPoints; ++i)
        {
            const double lLo = std::log2(20.0 * std::pow(1000.0, i / 128.0));
            const double lHi = std::log2(20.0 * std::pow(1000.0, (i + 1.0) / 128.0));
            while (p < nPts && pts[(size_t) p].logf < lLo)
                ++p;
            int q = p;
            float mag = -120.0f;
            bool any = false;
            while (q < nPts && pts[(size_t) q].logf <= lHi)
            {
                mag = juce::jmax(mag, pts[(size_t) q].db);
                ++q;
                any = true;
            }
            if (any)
            {
                fresh[(size_t) i] = mag;
            }
            else if (p > 0 && q < nPts) // 带内无 bin：相邻 bin 的 dB 插值
            {
                const double mid = 0.5 * (lLo + lHi);
                const double t = (mid - pts[(size_t) (p - 1)].logf)
                    / (pts[(size_t) q].logf - pts[(size_t) (p - 1)].logf);
                fresh[(size_t) i] = (float) (juce::jlimit(0.0, 1.0, t)
                    * (pts[(size_t) q].db - pts[(size_t) (p - 1)].db) + pts[(size_t) (p - 1)].db);
            }
            else // 边缘带没有 bin：平铺最近的值，别掉到 -96
                fresh[(size_t) i] = p > 0 ? pts[(size_t) (p - 1)].db : pts[(size_t) q].db;
            if (!any)
                p = q;
        }
        // 跨带 1-2-1 平滑两遍（合成为 [1,4,6,4,1]/16 二项式核，接近
        // FabFilter 的顺滑度）+ 快起慢落的时域包络（60 fps 下每帧
        // 1.25 dB = 每秒 75 dB，与 30 fps 时代的观感一致）。
        std::array<float, v4h::EqCurve::kSpectrumPoints> smooth{};
        for (int pass = 0; pass < 2; ++pass)
        {
            const auto& src = pass == 0 ? fresh : smooth;
            std::array<float, v4h::EqCurve::kSpectrumPoints> dst{};
            for (int i = 0; i < v4h::EqCurve::kSpectrumPoints; ++i)
            {
                const float lo = src[(size_t) juce::jmax(0, i - 1)];
                const float hi = src[(size_t) juce::jmin(v4h::EqCurve::kSpectrumPoints - 1, i + 1)];
                dst[(size_t) i] = 0.25f * lo + 0.5f * src[(size_t) i] + 0.25f * hi;
            }
            smooth = dst;
        }
        for (int i = 0; i < v4h::EqCurve::kSpectrumPoints; ++i)
        {
            const float next = juce::jmax(smooth[(size_t) i], spectrumDb_[(size_t) i] - 1.25f);
            spectrumChanged |= next != spectrumDb_[(size_t) i];
            spectrumDb_[(size_t) i] = next;
        }
    }

    // 把实时数据推给可见的曲线图；只在数据真的变了时才重绘（空闲时
    // 两个 FFT + 整条曲线的每帧重绘是大头）。
    const double fs = processor_.getSampleRate();
    if (scope_.isVisible())
        scope_.update(spectrumDb_, fs);

    for (auto& pg : groups_)
    {
        if (pg->page != currentPage_ || pg->collapsed)
            continue;
        if (pg->grMeter != nullptr)
            pg->grMeter->setLevel(pg->groupId == "groupFet" ? fetGr : limGr);
        if (pg->curve != nullptr)
        {
            pg->curve->setSampleRate(fs); // 变化时自己触发重绘
            // 动态曲线的幽灵点画的是 deGainDb_，跟 GR 一起动。
            if (spectrumChanged || (grChanged && pg->curve->isDynamic()))
                pg->curve->repaint();
        }
        if (pg->strip != nullptr && grChanged)
            pg->strip->repaint();
    }
}

// --- 预设与 A/B ------------------------------------------------------------

juce::File ViPER4HostAudioProcessorEditor::presetsDir() const
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("ViPER4Host")
        .getChildFile("Presets");
    dir.createDirectory();
    return dir;
}

void ViPER4HostAudioProcessorEditor::refreshPresetList()
{
    userPresetFiles_ = presetsDir().findChildFiles(juce::File::findFiles, false, "*.xml");
    std::sort(userPresetFiles_.begin(), userPresetFiles_.end(),
        [](const juce::File& a, const juce::File& b) {
            return a.getFileName().compareNatural(b.getFileName()) < 0;
        });
    // 当前载入的预设被外部删掉时清空跟踪；语言切换等场景文字一并更新。
    if (currentPresetFile_ != juce::File()
        && userPresetFiles_.indexOf(currentPresetFile_) < 0)
        currentPresetFile_ = juce::File();
    updatePresetButtonText();
}

void ViPER4HostAudioProcessorEditor::updatePresetButtonText()
{
    presetButton_.setPlaceholder(currentPresetFile_ == juce::File());
    presetButton_.setButtonText(currentPresetFile_ != juce::File()
        ? currentPresetFile_.getFileNameWithoutExtension()
        : v4h::localisation::tr(
            v4h::localisation::normaliseLanguageCode(processor_.getUiLanguage()), "presetLabel"));
}

void ViPER4HostAudioProcessorEditor::loadPreset(const juce::File& file)
{
    if (! file.existsAsFile())
        return;
    auto xml = juce::parseXML(file);
    if (xml == nullptr)
        return; // 坏文件：不应用也不假装已载入（否则按钮/保存预填全错位）。
    // 预设目录里可能被放进任意的 XML（手册鼓励分享预设文件）；
    // 不是本插件的参数树就不动当前状态。
    auto tree = juce::ValueTree::fromXml(*xml);
    if (tree.getType() != processor_.getParametersState().state.getType())
        return;
    processor_.applyStateTree(tree);
    currentPresetFile_ = file;
    refreshFileStatuses(); // 预设可能带不同的卷积/DDC 路径
    updatePresetButtonText(); // 文件列表没变，无需重扫磁盘。
}

void ViPER4HostAudioProcessorEditor::openPresetMenu()
{
    refreshPresetList(); // 外部增删过的预设文件也能出现在这次菜单里
    const auto lang = v4h::localisation::normaliseLanguageCode(processor_.getUiLanguage());

    // 每个预设一个子菜单：载入/重命名/删除；当前载入的打勾。
    // 条目用 action 闭包直接按值捕获文件，免去 id 编解码，也避免
    // "打开菜单后文件被外部增删"导致的索引错位。
    juce::PopupMenu menu;
    for (const auto& file : userPresetFiles_)
    {
        juce::PopupMenu sub;
        sub.addItem(v4h::localisation::tr(lang, "presetLoad"),
            [self = juce::Component::SafePointer<ViPER4HostAudioProcessorEditor>(this), file]
            { if (self != nullptr) self->loadPreset(file); });
        sub.addItem(v4h::localisation::tr(lang, "presetRename"),
            [self = juce::Component::SafePointer<ViPER4HostAudioProcessorEditor>(this), file]
            { if (self != nullptr) self->renamePresetDialog(file); });
        sub.addItem(v4h::localisation::tr(lang, "presetDelete"),
            [self = juce::Component::SafePointer<ViPER4HostAudioProcessorEditor>(this), file]
            { if (self != nullptr) self->deletePresetWithConfirm(file); });
        menu.addSubMenu(file.getFileNameWithoutExtension(), sub, true, nullptr,
            file == currentPresetFile_);
    }
    if (userPresetFiles_.size() > 0)
        menu.addSeparator();
    menu.addItem(v4h::localisation::tr(lang, "presetSave"),
        [self = juce::Component::SafePointer<ViPER4HostAudioProcessorEditor>(this)]
        { if (self != nullptr) self->savePresetDialog(); });
    menu.addItem(v4h::localisation::tr(lang, "presetOpenFolder"),
        [self = juce::Component::SafePointer<ViPER4HostAudioProcessorEditor>(this)]
        { if (self != nullptr) self->presetsDir().startAsProcess(); });
    // 弹层窗口挂在桌面、不在编辑器树里，target 的 LnF 不会自动传进来；
    // 不显式设置就会拿到全局默认 LnF（V2 条纹原版样式）。与 ComboBox
    // 弹层同款做法（其内部就是 menu.setLookAndFeel）。
    menu.setLookAndFeel(&lookAndFeel_);
    // 与主题一致：同按钮宽、单列、同条目高。
    menu.showMenuAsync(juce::PopupMenu::Options()
            .withTargetComponent(&presetButton_)
            .withMinimumWidth(presetButton_.getWidth())
            .withMaximumNumColumns(1)
            .withStandardItemHeight(presetButton_.getHeight()));
}

void ViPER4HostAudioProcessorEditor::savePresetDialog()
{
    const auto lang = v4h::localisation::normaliseLanguageCode(processor_.getUiLanguage());
    auto* window = new juce::AlertWindow(v4h::localisation::tr(lang, "presetSave"), {},
        juce::MessageBoxIconType::NoIcon, this);
    // 预填当前预设名：直接确定即覆盖当前预设，改名即另存为新预设。
    const auto prefill = currentPresetFile_ != juce::File()
        ? currentPresetFile_.getFileNameWithoutExtension()
        : juce::String("preset");
    window->addTextEditor("name", prefill);
    window->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    window->enterModalState(true, juce::ModalCallbackFunction::create(
        [self = juce::Component::SafePointer<ViPER4HostAudioProcessorEditor>(this),
         window](int result)
        {
            // 编辑器可能在对话框开着时被 DAW 关闭，回调先验指针仍存活。
            if (self == nullptr || result != 1)
                return;
            // Windows 文件名的非法字符：替换，不拒绝。
            auto name = window->getTextEditorContents("name").trim();
            for (const char* p = "/\\:*?\"<>|"; *p != '\0'; ++p)
                name = name.replaceCharacter(static_cast<juce::juce_wchar>(*p), '_');
            if (name.isNotEmpty())
            {
                auto xml = self->processor_.getParametersState().copyState().createXml();
                // 窗口尺寸是本机 UI 状态，不跟预设文件走（预设是拿来分享的）。
                xml->removeAttribute("uiWidth");
                xml->removeAttribute("uiHeight");
                xml->setAttribute("presetName", name);
                const auto saved = self->presetsDir().getChildFile(name + ".xml");
                if (xml->writeTo(saved))
                {
                    // 保存成功后跟踪该预设（既作按钮反馈，也让下次保存预填此名）。
                    self->currentPresetFile_ = saved;
                    self->refreshPresetList();
                }
                else
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::MessageBoxIconType::WarningIcon,
                        v4h::localisation::tr(self->processor_.getUiLanguage(), "presetSave"),
                        v4h::localisation::tr(self->processor_.getUiLanguage(), "presetSaveFailed"));
            }
        }),
        true);
}

void ViPER4HostAudioProcessorEditor::deletePresetWithConfirm(const juce::File& file)
{
    const auto lang = v4h::localisation::normaliseLanguageCode(processor_.getUiLanguage());
    juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon,
        v4h::localisation::tr(lang, "presetDelete"),
        v4h::localisation::tr(lang, "presetDeleteConfirm") + "\n" + file.getFileName(),
        {}, {}, this,
        juce::ModalCallbackFunction::create(
            [self = juce::Component::SafePointer<ViPER4HostAudioProcessorEditor>(this),
             file](int ok)
            {
                // 编辑器可能在对话框开着时被 DAW 关闭，回调先验指针仍存活。
                if (self == nullptr || !ok)
                    return;
                file.deleteFile();
                // 删的正好是当前载入的预设时清掉跟踪（refreshPresetList 校验文件仍在）。
                if (self->currentPresetFile_ == file)
                    self->currentPresetFile_ = juce::File();
                self->refreshPresetList();
            }));
}

void ViPER4HostAudioProcessorEditor::renamePresetDialog(const juce::File& file)
{
    const auto lang = v4h::localisation::normaliseLanguageCode(processor_.getUiLanguage());
    auto* window = new juce::AlertWindow(v4h::localisation::tr(lang, "presetRename"), {},
        juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor("name", file.getFileNameWithoutExtension());
    window->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    window->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    window->enterModalState(true, juce::ModalCallbackFunction::create(
        [self = juce::Component::SafePointer<ViPER4HostAudioProcessorEditor>(this),
         window, file, lang](int result)
        {
            // 编辑器可能在对话框开着时被 DAW 关闭，回调先验指针仍存活。
            if (self == nullptr || result != 1)
                return;
            // 与保存预设一致：Windows 文件名非法字符替换，不拒绝。
            auto name = window->getTextEditorContents("name").trim();
            for (const char* p = "/\\:*?\"<>|"; *p != '\0'; ++p)
                name = name.replaceCharacter(static_cast<juce::juce_wchar>(*p), '_');
            if (name.isEmpty())
                return;
            const auto target = self->presetsDir().getChildFile(name + ".xml");
            if (target == file)
                return; // 名字没变，视作无操作（否则会被当失败误报）。
            if (! file.moveFileTo(target))
            {
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
                    v4h::localisation::tr(lang, "presetRename"),
                    v4h::localisation::tr(lang, "presetRenameFailed"));
                return;
            }
            // 改名的正好是当前载入的预设时，把跟踪跟到新名字上。
            if (self->currentPresetFile_ == file)
                self->currentPresetFile_ = target;
            self->refreshPresetList();
        }),
        true);
}

ViPER4HostAudioProcessorEditor::ParamGroup* ViPER4HostAudioProcessorEditor::addGroup(
    int page, const juce::String& groupId, const std::vector<juce::String>& paramIds)
{
    auto pg = std::make_unique<ParamGroup>();
    // 在创建滑块数值框之前就让分组继承编辑器主题。
    content_.addAndMakeVisible(pg->group);
    pg->groupId = groupId;
    pg->page = page;
    auto& fold = pg->fold;
    fold.glyph = groupId == "groupConv" ? v4h::theme::Icon::disc
        : static_cast<v4h::theme::Icon>(pg->page);
    fold.tint = groupId == "groupDdc" ? v4h::theme::mint : v4h::theme::tints[pg->page];
    fold.foldable = groupId != "groupSpk";
    fold.setClickingTogglesState(fold.foldable);
    fold.setInterceptsMouseClicks(fold.foldable, false);
    fold.setWantsKeyboardFocus(fold.foldable);
    if (fold.foldable)
    {
        pg->collapsed = groupId != "groupConv" && groupId != "groupDdc"
            && groupId != "groupEq" && groupId != "groupMaster";
        fold.setToggleState(!pg->collapsed, juce::dontSendNotification);
        fold.onClick = [this, &group = *pg] {
            group.collapsed = !group.fold.getToggleState();
            resized();
            if (!group.collapsed)
                revealGroup(group);
        };
    }
    pg->group.addAndMakeVisible(fold);

    const auto lang = v4h::localisation::normaliseLanguageCode(processor_.getUiLanguage());
    // 分组的启用开关（如果有）放进标题栏。参数表里排在
    // 后面的其他 "*Enable"（如合并进 groupMbc 的频段行 mbc1Enable）
    // 不算数，保持普通开关行。
    juce::String enableId;
    const auto enableIt = std::find_if(paramIds.begin(), paramIds.end(),
        [](const juce::String& id) { return id.endsWith("Enable"); });
    if (enableIt != paramIds.end())
    {
        enableId = *enableIt;
        pg->enableParamId = enableId;
        pg->enableAttachment = std::make_unique<juce::ParameterAttachment>(
            *processor_.getParametersState().getParameter(pg->enableParamId),
            [this, &group = *pg](float value) {
                // 启用时自动展示参数。关闭时保留视图，方便试听前后对比。
                if (value > 0.5f && group.collapsed)
                {
                    group.collapsed = false;
                    group.fold.setToggleState(true, juce::dontSendNotification);
                    resized();
                }
                refreshTabDots();
            },
            nullptr);
    }
    for (const auto& id : paramIds)
    {
        auto row = std::make_unique<ParamRow>();
        // 只有分组的启用开关进标题栏，其余参数行进网格。
        row->isEnable = id == enableId;
        bindRow(*row, id, lang, pg->group);
        if (row->isEnable)
            row->toggle.onClick = [this, &group = *pg, &toggle = row->toggle] {
                if (toggle.getToggleState() && toggle.hasKeyboardFocus(false))
                    revealGroup(group);
            };
        pg->rows.push_back(std::move(row));
    }

    if (groupId == "groupConv" || groupId == "groupDdc")
    {
        pg->hasFileRow = true;
        pg->fileKind = groupId == "groupConv" ? "convolverPath" : "ddcPath";
        pg->filePad.convolver = groupId == "groupConv";
        pg->filePad.onClick = [this, &group = *pg] { pickFile(group); };
        pg->filePad.onDrop = [this, &group = *pg](const juce::File& file) { loadFile(group, file); };
        pg->group.addAndMakeVisible(pg->filePad);
    }

    groups_.push_back(std::move(pg));
    return groups_.back().get();
}

void ViPER4HostAudioProcessorEditor::revealGroup(const ParamGroup& pg)
{
    if (!pg.group.isVisible())
        return;
    const auto area = viewport_.getViewArea();
    const auto card = pg.group.getBounds().expanded(0, gap);
    // 短卡只滚到能看到全部参数的位置；长卡从标题开始读。
    if (!area.contains(card))
        viewport_.setViewPosition(0, juce::jmin(card.getY(), card.getBottom() - area.getHeight()));
}

void ViPER4HostAudioProcessorEditor::bindRow(ParamRow& row, const juce::String& id,
    const juce::String& languageCode, juce::Component& parent)
{
    auto& apvts = processor_.getParametersState();
    auto* param = apvts.getParameter(id);
    jassert(param != nullptr);
    row.paramId = id;
    row.sliderAttachment.reset();
    row.comboAttachment.reset();
    row.buttonAttachment.reset();

    if (dynamic_cast<juce::AudioParameterBool*>(param) != nullptr)
    {
        row.toggle.onClick = nullptr;
        row.buttonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, id, row.toggle);
        // ButtonAttachment 的同步通知也覆盖宿主自动化和预设载入。
        if (id.endsWith("Auto"))
            row.toggle.onClick = [this] { resized(); };
        parent.addAndMakeVisible(row.toggle);
    }
    else if (auto* choiceParam = dynamic_cast<juce::AudioParameterChoice*>(param))
    {
        row.label.setJustificationType(juce::Justification::centredLeft);
        fillCombo(row.combo, id, choiceParam->choices, languageCode);
        row.comboAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, id, row.combo);
    }
    else
    {
        // 数值框是创建时向 LookAndFeel 要的(createSliderTextBox),必须先挂到
        // 组件树让 getLookAndFeel() 找到主题,否则拿到的是默认 LnF 的普通
        // Label,主题字号和圆角字段全都应用不上。
        parent.addAndMakeVisible(row.slider);
        const bool rotary = id.startsWith("limiter");
        row.slider.setSliderStyle(rotary ? juce::Slider::RotaryHorizontalVerticalDrag
                                         : juce::Slider::LinearHorizontal);
        row.slider.setTextBoxStyle(rotary ? juce::Slider::TextBoxBelow : juce::Slider::TextBoxRight,
            false, 90, 28);
        row.label.setJustificationType(juce::Justification::centredLeft);
        row.sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, id, row.slider);
        if (id.startsWith("de") && id.endsWith("Freq"))
        {
            // 仅改变滑块的位置映射，使低频部分与频响图一样容易微调。
            row.slider.setNormalisableRange({ row.slider.getMinimum(), row.slider.getMaximum(),
                [](double lo, double hi, double t) { return lo * std::pow(hi / lo, t); },
                [](double lo, double hi, double v) { return std::log(v / lo) / std::log(hi / lo); } });
        }
    }

    if (!row.isEnable)
    {
        parent.addAndMakeVisible(row.label);
        if (row.comboAttachment != nullptr)
            parent.addAndMakeVisible(row.combo);
    }
}

void ViPER4HostAudioProcessorEditor::addBandSelector(ParamGroup& pg, int maxBands)
{
    const auto select = [this, &pg](int band) { selectBand(pg, band); };
    if (pg.curve)
        pg.curve->onSelect = select;
    else
        pg.strip->onSelect = select;
    const juce::String prefix = pg.curve ? "de1" : "mbc1";
    for (auto& row : pg.rows)
        if (row->paramId.startsWith(prefix))
            row->bandSuffix = row->paramId.substring(prefix.length());
    for (int index = 0; index < maxBands; ++index)
    {
        auto button = std::make_unique<juce::TextButton>(juce::String(index + 1));
        button->onClick = [select, index] { select(index); };
        button->setToggleable(true);
        pg.group.addChildComponent(*button);
        pg.bandButtons.push_back(std::move(button));
    }
    pg.bandButtons.front()->setToggleState(true, juce::dontSendNotification);
}

void ViPER4HostAudioProcessorEditor::selectBand(ParamGroup& pg, int band)
{
    if (band < 0 || band >= pg.bandCount || band == pg.selectedBand)
        return;
    pg.bandButtons[(size_t) pg.selectedBand]->setToggleState(false, juce::dontSendNotification);
    pg.selectedBand = band;
    pg.bandButtons[(size_t) band]->setToggleState(true, juce::dontSendNotification);
    if (pg.curve)
        pg.curve->setSelectedBand(band);
    else
        pg.strip->setSelectedBand(band);
    const auto lang = v4h::localisation::normaliseLanguageCode(processor_.getUiLanguage());
    const auto prefix = (pg.curve ? "de" : "mbc") + juce::String(band + 1);
    for (auto& row : pg.rows)
        if (row->bandSuffix.isNotEmpty())
            bindRow(*row, prefix + row->bandSuffix, lang, pg.group);
    resized();
}

// 页签上的薄荷绿指示灯反映实际开关状态，与展开状态无关。
void ViPER4HostAudioProcessorEditor::refreshTabDots()
{
    auto& apvts = processor_.getParametersState();
    bool pageActive[numPages] = {};
    for (auto& pg : groups_)
    {
        if (pg->enableParamId.isEmpty())
            continue;
        auto* param = apvts.getParameter(pg->enableParamId);
        if (param != nullptr && param->getValue() > 0.5f)
            pageActive[pg->page] = true;
    }
    for (int i = 0; i < numPages; ++i)
        pageButtons_[i].setActiveDot(pageActive[i]);
}

void ViPER4HostAudioProcessorEditor::updateBands()
{
    auto& apvts = processor_.getParametersState();
    const auto bandCount = [&apvts](const char* id) -> int {
        auto* param = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(id));
        jassert(param != nullptr);
        return param != nullptr ? param->getIndex() : 0;
    };
    constexpr int eqCounts[] = { 10, 15, 25, 31 };
    const int eqN = eqCounts[bandCount("eqBandCount")];
    const int deN = bandCount("deBandCount") + 1;
    // 引擎只支持 3/5 段，界面档位与之对应（0 = 3 段，1 = 5 段）。
    const int mbcN = bandCount("mbcBandCount") == 0 ? 3 : 5;

    // EQ / MBC 的图形跟随频段数变化。
    for (auto& pg : groups_)
    {
        const auto& gid = pg->groupId;
        if (!pg->curve && !pg->strip)
            continue;
        const int count = pg->strip ? mbcN : gid == "groupEq" ? eqN : deN;
        if (pg->bandCount == count)
            continue;
        pg->bandCount = count;
        if (pg->curve)
            pg->curve->setBands(gid == "groupEq" ? "eqBand" : "de", count);
        else
            pg->strip->setBands(count);
        if (pg->selectedBand >= count)
            selectBand(*pg, count - 1);
    }
    resized();
}

void ViPER4HostAudioProcessorEditor::fillCombo(
    juce::ComboBox& combo, const juce::String& paramId,
    const juce::StringArray& choices, const juce::String& languageCode)
{
    const int selected = combo.getSelectedItemIndex();
    combo.clear(juce::dontSendNotification);
    for (int i = 0; i < choices.size(); ++i)
    {
        auto text = v4h::localisation::choiceText(paramId, i, languageCode);
        combo.addItem(text.isNotEmpty() ? text : choices[static_cast<size_t>(i)], i + 1);
    }
    combo.setSelectedItemIndex(selected, juce::dontSendNotification);
}

void ViPER4HostAudioProcessorEditor::pickFile(ParamGroup& group)
{
    const bool isConv = group.fileKind == "convolverPath";
    const auto language = v4h::localisation::normaliseLanguageCode(processor_.getUiLanguage());
    fileChooser_ = std::make_unique<juce::FileChooser>(
        v4h::localisation::tr(language, "chooseFile"), juce::File::getCurrentWorkingDirectory(),
        isConv ? "*.wav;*.aiff;*.aif;*.flac" : "*.ddc;*.txt");
    fileChooser_->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, &group](const juce::FileChooser& fc) {
            if (fc.getResult().existsAsFile())
                loadFile(group, fc.getResult());
        });
}

void ViPER4HostAudioProcessorEditor::loadFile(ParamGroup& group, const juce::File& file)
{
    const auto path = file.getFullPathName();
    const auto error = group.filePad.convolver ? processor_.loadConvolverFile(path)
                                               : processor_.loadDdcFile(path);
    if (error.isEmpty())
        refreshFileStatus(group);
    else
    {
        group.filePad.failed = true;
        group.filePad.status = v4h::localisation::tr(processor_.getUiLanguage(), error);
        group.filePad.setDescription(group.filePad.status);
        group.filePad.repaint();
    }
}

void ViPER4HostAudioProcessorEditor::refreshFileStatus(ParamGroup& group)
{
    const auto path = processor_.getParametersState().state.getProperty(group.fileKind, {}).toString();
    auto& pad = group.filePad;
    pad.failed = false;
    pad.status = path.isEmpty()
        ? v4h::localisation::tr(processor_.getUiLanguage(), "fileDrop")
              + (pad.convolver ? "   WAV / AIFF / FLAC" : "   DDC / TXT")
        : juce::File(path).getFileName();
    pad.setDescription(pad.status);
    pad.repaint();
}

void ViPER4HostAudioProcessorEditor::refreshFileStatuses()
{
    for (auto& pg : groups_)
        if (pg->hasFileRow)
            refreshFileStatus(*pg);
}

void ViPER4HostAudioProcessorEditor::relabelAll(const juce::String& languageCode)
{
    using namespace v4h::localisation;
    const auto lang = normaliseLanguageCode(languageCode);

    languageBox_.setTitle(tr(lang, "uiLanguage"));
    scope_.setButtonText(tr(lang, "outputSpectrum"));
    bypass_.setButtonText(tr(lang, "bypass"));
    for (int i = 0; i < numPages; ++i)
        pageButtons_[i].setButtonText(tr(lang, pageKeys[i]));

    for (auto& pg : groups_)
    {
        pg->group.setText(tr(lang, pg->groupId));
        pg->fold.setButtonText(pg->group.getText());
        for (auto& button : pg->bandButtons)
            button->setTitle(tr(lang, "editBand") + " " + button->getButtonText());
        for (auto& row : pg->rows)
        {
            const auto name = row->isEnable ? pg->group.getText() : tr(lang, labelKey(row->paramId));
            row->toggle.setTitle(name);
            if (row->isEnable)
                continue;
            row->label.setText(name, juce::dontSendNotification);
            row->slider.setTitle(name);
            row->combo.setTitle(name);
            if (row->comboAttachment != nullptr)
                if (auto* choiceParam = dynamic_cast<juce::AudioParameterChoice*>(
                        processor_.getParametersState().getParameter(row->paramId)))
                    fillCombo(row->combo, row->paramId, choiceParam->choices, lang);
        }
        if (pg->hasFileRow)
        {
            pg->filePad.label = tr(lang, pg->filePad.convolver ? "convFile" : "ddcFile");
            pg->filePad.setButtonText(tr(lang, "chooseFile"));
            pg->filePad.setTitle(pg->filePad.label);
            refreshFileStatus(*pg);
        }
    }

    abCopy_.setButtonText(tr(lang, "abCopy"));
    refreshPresetList(); // 重建下拉框，带上已翻译的预设名

    // 参数名列宽按"本分组内最长标签"实测：固定宽度是按英文最长标签留的，
    // 中文标签短，会在名字和控件之间留出一大块空白。分组之间垂直堆叠，
    // 各用各的列宽即可，组内对齐由同一列宽保证。+12 = 描边内边距 + 呼吸空间。
    const auto labelFont = lookAndFeel_.withDefaultMetrics(juce::FontOptions(15.0f));
    for (auto& pg : groups_)
    {
        int maxW = 0;
        const auto measure = [&labelFont, &maxW](const juce::String& s) {
            maxW = juce::jmax(maxW,
                (int) std::ceil(juce::GlyphArrangement::getStringWidth(labelFont, s)));
        };
        for (auto& row : pg->rows)
            if (!row->isEnable)
                measure(row->label.getText());
        if (maxW > 0)
            pg->labelWidth = maxW + 12;
    }
    resized(); // 列宽变了，重排
}

void ViPER4HostAudioProcessorEditor::resized()
{
    using namespace v4h::theme;
    if (getWidth() <= 0 || getHeight() <= 0)
        return;

    railWidth_ = juce::jlimit(164, 228, getWidth() * 24 / 100);
    auto body = getLocalBounds();
    auto rail = body.removeFromLeft(railWidth_);
    auto toolbar = body.removeFromTop(headerHeight).reduced(16, 0);
    auto language = toolbar.removeFromRight(getWidth() >= 760 ? 134 : 115);
    languageBox_.setBounds(language.withSizeKeepingCentre(language.getWidth(), 32).translated(0, -1));
    toolbar.removeFromRight(40);
    const int copyWidth = getWidth() >= 760 ? 90 : 76;
    const int presetWidth = juce::jmin(320, toolbar.getWidth() - (2 * 37 + copyWidth + 28));
    presetButton_.setBounds(toolbar.removeFromLeft(presetWidth).withSizeKeepingCentre(presetWidth, 36));
    toolbar.removeFromLeft(12);
    for (auto& button : abButtons_)
    {
        button.setBounds(toolbar.removeFromLeft(37).withSizeKeepingCentre(37, 36));
        toolbar.removeFromLeft(6);
    }
    abCopy_.setBounds(toolbar.removeFromLeft(copyWidth).withSizeKeepingCentre(copyWidth, 36));

    // 高度很小时优先保留六个入口和旁路，插画让出空间。
    rail.removeFromTop(headerHeight);
    rail.reduce(12, getHeight() < 400 ? 4 : 12);
    bypass_.setBounds(rail.removeFromBottom(getHeight() < 400 ? 32 : 42));
    rail.removeFromBottom(getHeight() < 400 ? 3 : 12);
    const int tabStep = juce::jmin(52, rail.getHeight() / numPages);
    auto tabs = rail.removeFromBottom(tabStep * numPages);
    for (auto& button : pageButtons_)
        button.setBounds(tabs.removeFromTop(tabStep).withTrimmedBottom(tabStep > 40 ? 4 : 0));

    viewport_.setBounds(body);
    const int contentWidth = viewport_.getMaximumVisibleWidth();
    const int inset = 16;
    const int columnWidth = contentWidth - 2 * inset;
    int y = inset;

    // EQ 卡片自带频谱。极矮的宿主窗口只显示可操作的效果面板。
    scope_.setVisible(currentPage_ != 1 && getHeight() >= 400);
    if (scope_.isVisible())
    {
        const int preferred = getHeight() - (currentPage_ == 5 ? 494 : 450);
        const int scopeHeight = scope_.getToggleState() ? juce::jlimit(110, 204, preferred) : 45;
        scope_.setBounds(inset, y, columnWidth, scopeHeight);
        y += scopeHeight + gap;
    }

    for (auto& pg : groups_)
    {
        pg->group.setVisible(pg->page == currentPage_);
        if (!pg->group.isVisible())
            continue;

        const bool expanded = !pg->collapsed && pg->fold.foldable;
        pg->fold.setBounds(0, 0, columnWidth - (pg->enableParamId.isEmpty() ? 0 : 66), titleHeight);
        int top = titleHeight + (expanded ? gap : 0);
        const auto graphic = [&](juce::Component* view, int h) {
            if (view == nullptr)
                return;
            view->setVisible(expanded);
            if (expanded)
            {
                view->setBounds(14, top, columnWidth - 28, h);
                top += h + 6;
            }
        };
        graphic(pg->curve.get(), curveHeight);
        graphic(pg->strip.get(), stripHeight);
        graphic(pg->siView.get(), siViewHeight);
        graphic(pg->grMeter.get(), grMeterHeight);
        const bool master = pg->groupId == "groupMaster";
        int dialIndex = 0;

        if (pg->hasFileRow)
        {
            pg->filePad.setVisible(expanded);
            if (expanded)
            {
                pg->filePad.setBounds(15, top, columnWidth - 30, filePadHeight);
                top += filePadHeight + (pg->filePad.convolver ? 6 : 0);
            }
        }

        for (auto& row : pg->rows)
        {
            if (row->isEnable)
            {
                row->toggle.setBounds(columnWidth - 66, 0, 56, titleHeight);
                continue;
            }
            row->label.setVisible(expanded);
            row->slider.setVisible(expanded && row->sliderAttachment != nullptr);
            row->toggle.setVisible(expanded && row->buttonAttachment != nullptr);
            row->combo.setVisible(expanded && row->comboAttachment != nullptr);
            if (!expanded)
                continue;
            if (master)
            {
                const int span = (columnWidth - 30) / static_cast<int>(pg->rows.size());
                auto dial = juce::Rectangle<int>(15 + span * dialIndex++, top, span, dialRowHeight);
                row->label.setJustificationType(juce::Justification::centred);
                row->label.setBounds(dial.removeFromTop(22));
                row->slider.setBounds(dial);
                continue;
            }
            auto rowBounds = juce::Rectangle<int>(15, top + 3, columnWidth - 30, rowHeight - 6);
            row->label.setBounds(rowBounds.removeFromLeft(juce::jmin(pg->labelWidth + 4, columnWidth * 2 / 5)));
            if (row->buttonAttachment != nullptr)
                row->toggle.setBounds(rowBounds.removeFromRight(56));
            else if (row->comboAttachment != nullptr)
                row->combo.setBounds(rowBounds.removeFromRight(juce::jmin(215, rowBounds.getWidth())));
            else
                row->slider.setBounds(rowBounds);
            top += rowHeight;
        }

        const int height = top + (dialIndex > 0 ? dialRowHeight : 0) + (expanded ? gap : 0) + cardShadow;
        pg->group.setBounds(inset, y, columnWidth, height);
        y += height + gap;
    }

    content_.setSize(contentWidth, y + inset - gap);
    // 滚动条出现或消失后可用宽度会变化，行高与列宽无关，第二次即稳定。
    if (viewport_.getMaximumVisibleWidth() != contentWidth)
        resized();
    repaint();
}

void ViPER4HostAudioProcessorEditor::paint(juce::Graphics& g)
{
    using namespace v4h::theme;
    const float rail = (float) railWidth_;
    const auto canvas = getLocalBounds().toFloat();
    g.fillAll(c(background));
    g.setGradientFill(juce::ColourGradient(c(0xffffd6e6), 0, 0, c(0xffede1ff),
        0, canvas.getBottom(), false));
    g.fillRect(canvas.withWidth(rail));
    const auto clip = g.getClipBounds();
    g.setColour(c(0x27bc77ad));
    for (int y = clip.getY() / 16 * 16; y < clip.getBottom() + 2; y += 16)
        for (int x = clip.getX() / 16 * 16 + (y % 32 == 0 ? 0 : 8); x < clip.getRight() + 2; x += 16)
            g.fillEllipse((float) x - 1.1f, (float) y - 1.1f, 2.2f, 2.2f);

    g.setColour(c(header));
    g.fillRect(canvas.withTrimmedLeft(rail).withHeight(headerHeight));
    g.setColour(c(outline));
    g.fillRect(rail - 1, 0.0f, 1.8f, canvas.getHeight());
    g.fillRect(rail, (float) headerHeight - 1, canvas.getWidth() - rail, 1.6f);
    if (g.clipRegionIntersects({ 0, 0, getWidth(), headerHeight }))
        icon(g, Icon::globe, (float) languageBox_.getX() - 27, 21, 20, mint);
    if (clip.getX() > railWidth_)
        return;

    // 组合字标使用字体轮廓，缩放时描边和投影保持清晰。
    juce::GlyphArrangement letters;
    letters.addLineOfText(juce::Font(juce::FontOptions("Arial Black", 36.0f, juce::Font::plain)),
        ViPER4HostAudioProcessor::pluginDisplayName, 0, 0);
    juce::Path word;
    letters.createPath(word);
    const auto t = word.getTransformToScaleToFit({ 16.0f, 18.0f, rail - 32, 28.0f }, false)
        .followedBy(juce::AffineTransform::shear(-0.12f, 0).translated(4.0f, 0.0f));
    word.applyTransform(t);
    g.setColour(c(panel));
    g.strokePath(word, stroke(7));
    g.setColour(c(textBright));
    g.strokePath(word, stroke(4), juce::AffineTransform::translation(0, 1.5f));
    g.strokePath(word, stroke(3.0f));
    g.setGradientFill(juce::ColourGradient(c(0xffffdbe8), 0, 20, c(pink), 0, 43, false));
    g.fillPath(word);
    star(g, rail - 17, 14, 8, cream, true);
    star(g, 14, 48, 6, accent);

    const float room = (float) pageButtons_[0].getY() - headerHeight;
    if (mascot_ != nullptr && room > 62.0f)
    {
        auto art = juce::Rectangle<float>(4, (float) headerHeight, rail - 8, room);
        const float size = juce::jmin(art.getWidth() - 8, (room - 15) * 1.1f);
        art = art.withSizeKeepingCentre(size, size * 0.90f);
        const float cx = art.getCentreX(), cy = art.getCentreY();
        g.setColour(c(panel).withAlpha(0.70f));
        g.fillEllipse(art.withSizeKeepingCentre(size * 0.78f, size * 0.78f));
        star(g, cx - size * 0.43f, cy - size * 0.26f, 9, cream, true);
        star(g, cx + size * 0.43f, cy - size * 0.27f, 7, accent);
        star(g, cx + size * 0.42f, cy + size * 0.27f, 8, mint, true);
        mascot_->drawWithin(g, art, juce::RectanglePlacement::centred, 1.0f);
    }
}
