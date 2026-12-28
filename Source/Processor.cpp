#include "Processor.h"
#include "Editor.h"
#include <viper/ViPER.h>

namespace sakura
{
namespace
{
float gain(float db) { return juce::Decibels::decibelsToGain(db); }
float finite(float x) { return std::isfinite(x) ? x : 0.0f; }

template <typename Compressor>
void configureCompressor(Compressor& c, float db, float ratio, float attack, float release)
{
    constexpr float dbToLn = 0.11512925465f;
    c.threshold = db * dbToLn;
    c.ratio = 1.0f / ratio - 1.0f;
    c.knee = 4 * dbToLn;
    c.attack = attack * 0.001f;
    c.release = release * 0.001f;
    c.max_attack = 0.08f;
    c.max_release = 0.5f;
    c.crest = 0.2f;
    c.adapt = 2.5f;
    c.knee_multi = 2.0f;
    c.no_clip = true;
}

float mixTarget(const Values& v)
{
    return v[bypass] > 0.5f ? 0.0f : 0.01f * v[mix];
}
}

Processor::Processor() : AudioProcessor(BusesProperties()
    .withInput("Input", juce::AudioChannelSet::stereo(), true)
    .withOutput("Output", juce::AudioChannelSet::stereo(), true)), frames(block * 2)
{
    for (int i = 0; i < numKeys; ++i)
        raw[i] = state.getRawParameterValue(defs[i].id);
    setLatencySamples(latency);
}

Processor::~Processor() = default;

bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto& out = layout.getMainOutputChannelSet();
    return layout.getMainInputChannelSet() == out
        && (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono());
}

Values Processor::readValues() const noexcept
{
    Values v;
    for (int i = 0; i < numKeys; ++i)
        v[i] = raw[i]->load(std::memory_order_relaxed);
    return v;
}

void Processor::prepareToPlay(double sampleRate, int)
{
    const int hz = juce::roundToInt(sampleRate);
    currentRate.store(hz);
    trim.reset(juce::jmax(1.0, sampleRate), 0.015);
    wetMix.reset(juce::jmax(1.0, sampleRate), 0.015);
    engine.reset();
    if (supportsRate(hz))
    {
        engine = std::make_unique<ViPER>();
        engine->SetSamplingRate((uint32_t) hz);
        engine->ResetAllEffects();

        // Reserve lazy work buffers in the two upstream crossover effects before playback.
        Values warmup {};
        for (int k = 0; k < numKeys; ++k)
            warmup[k] = defs[k].initial;
        warmup[imageOn] = warmup[triOn] = 1;
        configure(warmup);
        std::fill(frames.begin(), frames.end(), 0.0f);
        engine->Process(frames, block);
    }
    reset();
}

void Processor::releaseResources()
{
    engine.reset();
    currentRate.store(0);
    for (auto& p : peaks) p.store(0);
}

void Processor::reset()
{
    const auto v = readValues();
    dry = {};
    writeIndex = 0;
    for (auto& p : peaks) p.store(0);
    trim.setCurrentAndTargetValue(gain(v[output]));
    wetMix.setCurrentAndTargetValue(mixTarget(v));
    if (engine)
    {
        engine->ResetAllEffects();
        configure(v);
        // ResetAllEffects re-arms the one-second anti-pop ramp even if disabled.
        engine->ApplyBass(engine->CurrentParams().bass);
        engine->ApplyBassMono(engine->CurrentParams().bass_mono);
    }
}

void Processor::configure(const Values& v)
{
    const auto on = [&v](Key k) { return v[k] > 0.5f; };
    const auto percent = [&v](Key k) { return v[k] * 0.01f; };
    const auto& last = engine->CurrentParams();
    viper::ViPERParams p;
    p.master_limiter.threshold = gain(v[ceiling]);
    p.master_limiter.output_volume = trim.getCurrentValue();
    if (on(channelOn))
    {
        p.master_limiter.channel_pan = percent(pan);
        p.master_limiter.left_gain = gain(v[leftGain]);
        p.master_limiter.right_gain = gain(v[rightGain]);
    }
    p.bass = { on(bassOn), on(bassMode) ? 2 : 0, (uint32_t) v[bassFreq], v[bassGain], false };
    p.bass_mono = { on(monoOn), 0, (uint32_t) v[monoFreq], v[monoGain], false };
    p.psychoacoustic_bass = { on(psyOn), (uint32_t) v[psyCut], percent(psyIntensity),
                              (uint32_t) v[psyOrder], percent(psyOriginal) };
    p.clarity = { on(clarityOn), (int) v[clarityMode], v[clarityGain] };
    p.tube_simulator = { on(tubeOn), (int) v[tubeType], percent(tubeDrive), percent(tubeMix) };
    // The ViPER reverb model internally doubles its dry parameter.
    p.reverb = { on(reverbOn), percent(room), percent(width), percent(damp), percent(wet), 0.5f };
    p.analog_x = { on(analogOn), (int) v[analogMode] };
    p.spectrum_extension = { on(spectrumOn), (int) v[spectrumFreq], v[exciter] };
    p.field_surround = { on(fieldOn), v[widen], v[centre], (short) v[depth] };
    p.diff_surround = { on(diffOn), v[delayMs], on(diffSide), percent(diffWet), v[diffLP] };
    p.stereo_imager = { on(imageOn), percent(lowWidth), percent(midWidth),
                        percent(highWidth), 200.0f, 4000.0f };
    p.cure = { on(cureOn), (int) v[curePreset] };
    p.equalizer.enable = on(eqOn);
    p.equalizer.band_count = 10;
    static_assert(eq16k - eq31 == 9);
    std::copy_n(v.begin() + eq31, 10, p.equalizer.band_levels.begin());
    p.dynamic_eq.enable = on(dynamicEqOn);
    p.dynamic_eq.band_count = 1;
    p.dynamic_eq.bands[0] = { v[filterFreq], v[filterQ], v[filterGain], v[filterThreshold],
                              v[filterAttack], v[filterRelease], (int) v[filterType] };
    p.playback_gain_control = { on(playOn), v[playStrength], v[playMax], percent(playLevel) };
    p.lufs = { on(lufsOn), v[target], v[maxGain], 1 };
    p.fet_compressor.enable = on(fetOn);
    configureCompressor(p.fet_compressor, v[fetThreshold], v[fetRatio], v[fetAttack], v[fetRelease]);
    auto& multi = p.multiband_compressor;
    multi.enable = on(triOn);
    multi.band_count = 3;
    multi.crossover_frequencies = { 200.0f, 4000.0f };
    for (int i = 0; i < 3; ++i)
    {
        multi.bands[i].enable = true;
        configureCompressor(multi.bands[i], v[lowThreshold + i], v[triRatio], 10, 120);
    }
    p.dynamic_system = { on(systemOn), 300, 6000, 60, 160,
                         percent(sideLow), percent(sideHigh), percent(strength) };
    p.speaker_correction.enable = on(speakerOn);

    // Many upstream setters reset filter history. Touch only the groups that changed.
    if (!(p.master_limiter == last.master_limiter)) engine->ApplyMasterLimiter(p.master_limiter);
    if (!(p.bass == last.bass)) engine->ApplyBass(p.bass);
    if (!(p.bass_mono == last.bass_mono)) engine->ApplyBassMono(p.bass_mono);
    if (!(p.psychoacoustic_bass == last.psychoacoustic_bass)) engine->ApplyPsychoacousticBass(p.psychoacoustic_bass);
    if (!(p.clarity == last.clarity)) engine->ApplyClarity(p.clarity);
    if (!(p.tube_simulator == last.tube_simulator)) engine->ApplyTubeSimulator(p.tube_simulator);
    if (!(p.reverb == last.reverb)) engine->ApplyReverb(p.reverb);
    if (!(p.analog_x == last.analog_x)) engine->ApplyAnalogX(p.analog_x);
    if (!(p.spectrum_extension == last.spectrum_extension)) engine->ApplySpectrumExtension(p.spectrum_extension);
    if (!(p.field_surround == last.field_surround)) engine->ApplyFieldSurround(p.field_surround);
    if (!(p.diff_surround == last.diff_surround)) engine->ApplyDiffSurround(p.diff_surround);
    if (!(p.stereo_imager == last.stereo_imager)) engine->ApplyStereoImager(p.stereo_imager);
    if (!(p.cure == last.cure)) engine->ApplyCure(p.cure);
    if (!(p.equalizer == last.equalizer)) engine->ApplyEqualizer(p.equalizer);
    if (!(p.dynamic_eq == last.dynamic_eq)) engine->ApplyDynamicEq(p.dynamic_eq);
    if (!(p.playback_gain_control == last.playback_gain_control)) engine->ApplyPlaybackGainControl(p.playback_gain_control);
    if (!(p.lufs == last.lufs)) engine->ApplyLufs(p.lufs);
    if (!(p.fet_compressor == last.fet_compressor)) engine->ApplyFetCompressor(p.fet_compressor);
    if (!(multi == last.multiband_compressor)) engine->ApplyMultibandCompressor(multi);
    if (!(p.dynamic_system == last.dynamic_system)) engine->ApplyDynamicSystem(p.dynamic_system);
    if (!(p.speaker_correction == last.speaker_correction)) engine->ApplySpeakerCorrection(p.speaker_correction);
}

void Processor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    render(buffer, false);
}

void Processor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    render(buffer, true);
}

void Processor::render(juce::AudioBuffer<float>& buffer, bool hostBypass)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() == 0 || buffer.getNumSamples() == 0) return;
    const auto values = readValues();
    if (engine) configure(values);
    wetMix.setTargetValue(mixTarget(values));
    if (engine) trim.setTargetValue(gain(values[output]));
    float peak[2] {};
    auto* l = buffer.getWritePointer(0);
    auto* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    for (int start = 0; start < buffer.getNumSamples();)
    {
        const int n = juce::jmin(trim.isSmoothing() ? 32 : block, buffer.getNumSamples() - start);
        for (int i = 0; i < n; ++i)
        {
            frames[i * 2] = finite(l[start + i]);
            frames[i * 2 + 1] = r ? finite(r[start + i]) : frames[i * 2];
        }
        if (engine)
        {
            if (trim.isSmoothing())
            {
                auto master = engine->CurrentParams().master_limiter;
                master.output_volume = trim.skip(n);
                engine->ApplyMasterLimiter(master);
            }
            engine->Process(frames, (uint32_t) n);
        }
        for (int i = 0; i < n; ++i)
        {
            const int j = start + i;
            const float amount = wetMix.getNextValue();
            const float w = hostBypass || !engine ? 0.0f : amount;
            const float dl = dry[0][writeIndex], dr = dry[1][writeIndex];
            dry[0][writeIndex] = finite(l[j]);
            dry[1][writeIndex] = r ? finite(r[j]) : dry[0][writeIndex];
            writeIndex = (writeIndex + 1) % latency;
            const float a = dl + w * (finite(frames[i * 2]) - dl);
            const float b = dr + w * (finite(frames[i * 2 + 1]) - dr);
            l[j] = r ? a : (a + b) * 0.5f;
            if (r) r[j] = b;
            peak[0] = std::max(peak[0], std::abs(l[j]));
            peak[1] = std::max(peak[1], std::abs(r ? r[j] : l[j]));
        }
        start += n;
    }
    for (int ch = 0; ch < 2; ++ch)
    {
        auto held = peaks[ch].load(std::memory_order_relaxed);
        while (peak[ch] > held && !peaks[ch].compare_exchange_weak(held, peak[ch], std::memory_order_relaxed)) {}
    }
}

juce::AudioProcessorParameter* Processor::getBypassParameter() const
{
    return state.getParameter(defs[bypass].id);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

void Processor::getStateInformation(juce::MemoryBlock& data)
{
    if (auto xml = state.copyState().createXml())
    {
        xml->setAttribute("editorLanguage", language.load());
        copyXmlToBinary(*xml, data);
    }
}

void Processor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size); xml && xml->hasTagName(state.state.getType()))
    {
        language.store(juce::jlimit(0, 2, xml->getIntAttribute("editorLanguage", 0)));
        xml->removeAttribute("editorLanguage");
        state.replaceState(juce::ValueTree::fromXml(*xml));
    }
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new sakura::Processor(); }
