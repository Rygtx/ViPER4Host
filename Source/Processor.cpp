#include "Processor.h"
#include "Editor.h"
#include "Language.h"
#include <viper/ViPER.h>
#include <algorithm>
#include <charconv>
#include <cstring>

namespace viperhost
{
namespace
{
constexpr int stateVersion = 3;
// A 4 MiB impulse and 64 KiB profile fit after Base64 encoding, with room for all parameters.
constexpr int maxPresetBytes = 8*1024*1024;

// Reject malformed parameter data before replacing any part of a project.
// An invalid choice can otherwise reach the DSP as a bank or band index.
bool validParameterData(const juce::XmlElement& xml,const State& state,Values& values)
{
    if (xml.getNumChildElements()!=numKeys) return false;
    std::array<bool,numKeys> seen {};
    for (const auto* child : xml.getChildIterator())
    {
        if (child->getTagName()!="PARAM" || child->getNumChildElements()!=0) return false;
        const auto* param = state.getParameter(child->getStringAttribute("id"));
        if (!param) return false;
        const auto index = param->getParameterIndex();
        if (index<0 || index>=numKeys || seen[index]) return false;
        seen[index] = true;
        const auto text = child->getStringAttribute("value").trim().toStdString();
        if (text.empty()) return false;
        const auto* first = text.data();
        const auto* last = first + text.size();
        float value = 0;
        const auto result = std::from_chars(first,last,value);
        const auto& range = param->getNormalisableRange();
        if (result.ec!=std::errc() || result.ptr!=last || !std::isfinite(value)
            || value<range.start || value>range.end
            || (param->isDiscrete() && std::trunc(value)!=value)) return false;
        values[index] = value;
    }
    return true;
}

float gain(float db) { return juce::Decibels::decibelsToGain(db); }
float finite(float x) { return std::isfinite(x) ? x : 0.0f; }

template <typename Compressor>
void configureCompressor(Compressor& c, const Values& v, CompressorKeys keys, bool linked = false)
{
    const auto get = [&](Key k) { return v[keys.field(k)]; };
    constexpr float dbToLn = 0.11512925465f;
    c.threshold = v[keys.threshold] * dbToLn;
    c.ratio = !linked && get(fetRaw) ? get(fetSlope) : 1.0f / v[linked ? triRatio : keys.ratio] - 1.0f;
    c.knee = get(fetKnee) * dbToLn;
    c.knee_auto = get(fetKneeAuto) != 0;
    c.gain = get(fetGain) * dbToLn;
    c.gain_auto = get(fetGainAuto) != 0;
    c.attack = v[keys.attack] * 0.001f;
    c.attack_auto = get(fetAttackAuto) != 0;
    c.release = v[keys.release] * 0.001f;
    c.release_auto = get(fetReleaseAuto) != 0;
    c.max_attack = get(fetMaxAttack) * 0.001f;
    c.max_release = get(fetMaxRelease) * 0.001f;
    c.crest = get(fetCrest) * 0.001f;
    c.adapt = get(fetAdapt);
    c.knee_multi = get(fetKneeMulti);
    c.no_clip = get(fetNoClip) != 0;
}
}

Processor::Processor() : AudioProcessor(BusesProperties()
    .withInput("Input", juce::AudioChannelSet::stereo(), true)
    .withOutput("Output", juce::AudioChannelSet::stereo(), true)), frames(block * 2)
{
    for (int i = 0; i < numKeys; ++i)
    {
        raw[i] = state.getRawParameterValue(defs[i].id);
        state.addParameterListener(defs[i].id,this);
    }
    defaultBaseline = presetBaseline = soundSignature(readValues());
    setLatencySamples(latency);
}

Processor::~Processor()
{
    for (const auto& d : defs) state.removeParameterListener(d.id,this);
}

void Processor::parameterChanged(const juce::String&, float)
{
    // APVTS publishes the raw value before calling its listeners.
    parameterRevision.fetch_add(1,std::memory_order_release);
}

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
    for (auto* ramp : {&wetMix,&leftTrim,&rightTrim,&monoMix})
        ramp->reset(juce::jmax(1.0, sampleRate), 0.015);
    engine.reset();
    correction.prepare(hz);
    if (supportsRate(hz))
    {
        for (auto& limiter : limiters) limiter.prepare(sampleRate);
        engine = std::make_unique<ViPER>();
        engine->SetSamplingRate((uint32_t) hz);
        engine->ResetAllEffects();

        // The upstream FET constructor enables processing even though
        // CurrentParams() starts with a disabled compressor.
        engine->ApplyFetCompressor({});
    }
    reset();
    currentRate.store(hz);
}

void Processor::releaseResources()
{
    auditionMono.store(false);
    auditionDry.store(false);
    engine.reset();
    correction.prepare(0);
    spectrum.reset();
    currentRate.store(0);
    hostBypassed.store(false);
    for (auto& r : reductions) r.store(0);
    for (auto& p : peaks) p.store(0);
}

void Processor::reset()
{
    correction.reset();
    appliedRevision = parameterRevision.load(std::memory_order_acquire);
    activeValues = readValues();
    const auto& v = activeValues;
    spectrum.reset();
    dry = {};
    writeIndex = 0;
    for (auto& p : peaks) p.store(0);
    hostBypassed.store(false);
    for (auto& r : reductions) r.store(0);
    for (auto& limiter : limiters) limiter.reset();
    monoMix.setCurrentAndTargetValue(0);
    updateOutput(true);
    if (engine)
    {
        engine->ResetAllEffects();
        configure(v);
        // ResetAllEffects re-arms the one-second anti-pop ramp even if disabled.
        engine->ApplyBass(engine->CurrentParams().bass);
        engine->ApplyBassMono(engine->CurrentParams().bass_mono);
    }
}

void Processor::updateMix(bool snap) noexcept
{
    const bool held = auditionDry.load(std::memory_order_relaxed);
    const bool offline = (held || auditioning) && isNonRealtime();
    const bool leavingPreview = auditioning && offline;
    const bool preview = held && !offline;
    const float target = preview || activeValues[bypass] > 0.5f ? 0.0f : 0.01f*activeValues[mix];
    // An offline bounce may start without a fresh prepareToPlay. Do not
    // include even the release fade from a live audition in the export.
    if (snap || leavingPreview) wetMix.setCurrentAndTargetValue(target);
    else wetMix.setTargetValue(target);
    auditioning = preview || (auditioning && wetMix.isSmoothing());
}

void Processor::updateOutput(bool snap)
{
    const auto& v = activeValues;
    const auto set = [snap](juce::SmoothedValue<float>& ramp, float value)
    {
        if (snap) ramp.setCurrentAndTargetValue(value);
        else ramp.setTargetValue(value);
    };
    if (snap) updateMix(true);
    // Ramp the effective gain once per channel. Simultaneous changes to
    // output, pan and trim then follow a straight line between the endpoints.
    const float level = gain(v[output]);
    const float balance = 0.01f*v[pan];
    const bool enabled = v[channelOn] > 0.5f;
    set(leftTrim,enabled ? level*gain(v[leftGain])*(1.0f-std::max(balance,0.0f)) : level);
    set(rightTrim,enabled ? level*gain(v[rightGain])*(1.0f+std::min(balance,0.0f)) : level);
    const float gate = gain(v[ceiling]);
    for (auto& limiter : limiters) limiter.setCeiling(gate);
}

void Processor::configure(const Values& v)
{
    const auto on = [&v](Key k) { return v[k] > 0.5f; };
    const auto percent = [&v](Key k) { return v[k] * 0.01f; };
    const auto& last = engine->CurrentParams();
    viper::ViPERParams p;
    p.bass = { on(bassOn), (int) v[bassMode], (uint32_t) v[bassFreq], v[bassGain], on(bassAntiPop) };
    p.bass_mono = { on(monoOn), (int) v[monoMode], (uint32_t) v[monoFreq], v[monoGain], on(monoAntiPop) };
    p.psychoacoustic_bass = { on(psyOn), (uint32_t) v[psyCut], percent(psyIntensity),
                              (uint32_t) v[psyOrder], percent(psyOriginal) };
    p.clarity = { on(clarityOn), (int) v[clarityMode], v[clarityGain] };
    p.tube_simulator = { on(tubeOn), (int) v[tubeType], percent(tubeDrive), percent(tubeMix) };
    // The ViPER reverb model internally doubles its dry parameter.
    p.reverb = { on(reverbOn), percent(room), percent(width), percent(damp), percent(wet), percent(reverbDry) };
    p.analog_x = { on(analogOn), (int) v[analogMode] };
    p.spectrum_extension = { on(spectrumOn), (int) v[spectrumFreq], v[exciter] };
    p.field_surround = { on(fieldOn), v[widen], v[centre], (short) v[depth] };
    p.diff_surround = { on(diffOn), v[delayMs], on(diffSide), percent(diffWet), v[diffLP] };
    p.stereo_imager = { on(imageOn), percent(lowWidth), percent(midWidth),
                        percent(highWidth), v[imageLow], v[imageHigh] };
    p.cure = { on(cureOn), (int) v[curePreset] };
    p.equalizer.enable = on(eqOn);
    const auto bank = graphicBanks[(int)v[eqBands]];
    p.equalizer.band_count = bank.size;
    std::copy_n(v.begin() + bank.start, bank.size, p.equalizer.band_levels.begin());
    p.dynamic_eq.enable = on(dynamicEqOn);
    p.dynamic_eq.band_count = 1 + (int)v[dynamicBands];
    static_assert(std::size(dynamicStart) == std::tuple_size_v<decltype(p.dynamic_eq.bands)>);
    for (int i=0; i<(int)p.dynamic_eq.band_count; ++i)
    {
        const auto get = [&](Key k) { return v[dynamicKey(i,k)]; };
        const int shape = (int)get(filterType);
        p.dynamic_eq.bands[i] = { get(filterFreq), std::min(get(filterQ),maxFilterQ(shape)),
                                  get(filterGain), get(filterThreshold), get(filterAttack), get(filterRelease), shape };
    }
    p.playback_gain_control = { on(playOn), v[playStrength], v[playMax], percent(playLevel) };
    p.lufs = { on(lufsOn), v[target], v[maxGain], (int)v[lufsSpeed] };
    p.fet_compressor.enable = on(fetOn);
    configureCompressor(p.fet_compressor,v,fetKeys);
    auto& multi = p.multiband_compressor;
    multi.enable = false;
    const int count = on(multiBands) ? 5 : 3;
    multi.band_count = count;
    for (int i = 0; i < count; ++i)
    {
        if (i+1 < count) multi.crossover_frequencies[i] = crossover(v,count,i);
        const auto keys = multiKeys[bandIndex(count,i)];
        multi.bands[i].enable = on(keys.enabled());
        if (multi.bands[i].enable && on(triOn)) multi.enable = true;
        configureCompressor(multi.bands[i],v,keys,!on(independentRatios));
    }
    // The X high-pass branches cancel when summed by DynamicBass.
    p.dynamic_system = { on(systemOn), (int)v[xLow], 5600, (int)v[yLow], (int)v[yHigh],
                         percent(sideLow), percent(sideHigh), percent(strength) };
    p.speaker_correction.enable = on(speakerOn);

    // Many upstream setters reset filter history. Touch only the groups that changed.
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
    // Snapshot the revision before reading parameters. Edits concurrent with
    // this read will be picked up again at the next block boundary.
    const auto revision = parameterRevision.load(std::memory_order_acquire);
    if (revision != appliedRevision)
    {
        // A/B may edit many parameters in succession. Keep the previous block's
        // coherent settings during the exchange without waiting for the editor.
        const auto seq = tuningSequence.load();
        if ((seq&1u)==0)
        {
            const auto next = readValues();
            if (seq==tuningSequence.load())
            {
                activeValues = next;
                appliedRevision = revision;
                updateOutput(false);
                if (engine) configure(activeValues);
            }
        }
    }
    // Compare through the same delay and 15 ms fade, without reconfiguring
    // the DSP or overwriting mix/bypass automation received during the hold.
    updateMix(false);
    hostBypassed.store(hostBypass,std::memory_order_relaxed);
    float peak[2] {};
    auto* l = buffer.getWritePointer(0);
    auto* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    // Fold the actual output down only for a live stereo audition. A host
    // bypass or an offline bounce must never contain even the release ramp.
    const bool mono = auditionMono.load(std::memory_order_relaxed);
    if (mono || monoMix.getCurrentValue()>0)
    {
        if (!r || hostBypass || !engine || isNonRealtime())
            monoMix.setCurrentAndTargetValue(0);
        else
            monoMix.setTargetValue(mono && activeValues[bypass]==0 && activeValues[mix]>0
                                   && !auditionDry.load(std::memory_order_relaxed) ? 1.0f : 0.0f);
    }
    for (int start = 0; start < buffer.getNumSamples();)
    {
        const int n = juce::jmin(block, buffer.getNumSamples() - start);
        for (int i = 0; i < n; ++i)
        {
            frames[i * 2] = finite(l[start + i]);
            frames[i * 2 + 1] = r ? finite(r[start + i]) : frames[i * 2];
        }
        if (engine)
        {
            // Same input stage order as ViPER::Process. Their file data and
            // five VHE kernels can be prepared independently of the main chain.
            correction.process(frames.data(),n,activeValues);
            engine->Process(frames, (uint32_t) n);
            // The wet gains precede the two independent lookahead limiters.
            for (int i = 0; i < n; ++i)
            {
                frames[2*i] = limiters[0].process(frames[2*i]*leftTrim.getNextValue());
                frames[2*i+1] = limiters[1].process(frames[2*i+1]*rightTrim.getNextValue());
            }
        }
        // A settled 100% mix needs no interpolation or delayed reads.
        // Still feed the dry delay so the next block can switch to bypass.
        const bool fullyWet = engine && !hostBypass && !wetMix.isSmoothing()
                           && wetMix.getCurrentValue() == 1.0f;
        for (int i = 0; i < n; ++i)
        {
            const int j = start + i;
            float a = finite(frames[i * 2]), b = finite(frames[i * 2 + 1]);
            if (!fullyWet)
            {
                const float amount = wetMix.getNextValue();
                const float w = hostBypass || !engine ? 0.0f : amount;
                a = (1.0f-w)*dry[0][writeIndex] + w*a;
                b = (1.0f-w)*dry[1][writeIndex] + w*b;
            }
            dry[0][writeIndex] = finite(l[j]);
            dry[1][writeIndex] = r ? finite(r[j]) : dry[0][writeIndex];
            writeIndex = (writeIndex + 1) % latency;
            l[j] = r ? a : a*0.5f + b*0.5f;
            if (r) r[j] = b;
            peak[0] = std::max(peak[0], std::abs(l[j]));
            peak[1] = std::max(peak[1], std::abs(r ? r[j] : l[j]));
        }
        start += n;
    }
    // Keep the ordinary render loop free of monitor branches. Recompute peaks
    // only during the temporary fold-down, including its short release.
    if (r && (monoMix.isSmoothing() || monoMix.getCurrentValue()>0))
    {
        peak[0] = peak[1] = 0;
        for (int i=0; i<buffer.getNumSamples(); ++i)
        {
            const float mid = l[i]*0.5f + r[i]*0.5f;
            const float amount = monoMix.getNextValue();
            l[i] = std::lerp(l[i],mid,amount);
            r[i] = std::lerp(r[i],mid,amount);
            peak[0] = std::max(peak[0],std::abs(l[i]));
            peak[1] = std::max(peak[1],std::abs(r[i]));
        }
    }
    spectrum.push(buffer);
    const auto publish = [](std::atomic<float>& slot,float value)
    {
        auto held = slot.load(std::memory_order_relaxed);
        while (value > held && !slot.compare_exchange_weak(held,value,std::memory_order_relaxed)) {}
    };
    for (int ch = 0; ch < 2; ++ch)
    {
        publish(peaks[ch],peak[ch]);
        const auto reduction = limiters[ch].takeReduction();
        if (reduction>0 && !hostBypass && wetMix.getCurrentValue()>0)
            publish(reductions[ch],reduction);
    }
}

juce::AudioProcessorParameter* Processor::getBypassParameter() const
{
    return state.getParameter(defs[bypass].id);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }

std::unique_ptr<juce::XmlElement> Processor::audioStateXml()
{
    auto xml = state.copyState().createXml();
    if (xml)
    {
        xml->setAttribute("parameterVersion", stateVersion);
        correction.save(*xml);
    }
    return xml;
}

bool Processor::restoreAudioState(juce::XmlElement& xml,Values& values)
{
    if (xml.getTagName()!=state.state.getType().toString() || xml.getStringAttribute("parameterVersion")!=juce::String(stateVersion)
        || !validParameterData(xml,state,values) || !correction.restore(xml))
        return false;

    xml.removeAttribute("editorLanguage");
    xml.removeAttribute("presetName");
    xml.removeAttribute("presetBaseline");
    xml.removeAttribute("parameterVersion");
    for (auto key : {irOn,ddcOn})
    {
        xml.removeAttribute(juce::String(defs[key].id)+"File");
        xml.removeAttribute(juce::String(defs[key].id)+"Data");
    }
    state.replaceState(juce::ValueTree::fromXml(xml));
    return true;
}

void Processor::getStateInformation(juce::MemoryBlock& data)
{
    if (auto xml = audioStateXml())
    {
        xml->setAttribute("editorLanguage", language.load());
        {
            const juce::ScopedLock lock(presetLock);
            if (presetName.isNotEmpty())
            {
                xml->setAttribute("presetName",presetName);
                xml->setAttribute("presetBaseline",juce::String::toHexString(presetBaseline));
            }
        }
        copyXmlToBinary(*xml, data);
    }
}

void Processor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
    {
        const int locale = juce::jlimit(0, style::languageCount-1, xml->getIntAttribute("editorLanguage", 0));
        const auto name = xml->getStringAttribute("presetName");
        const auto baseline = xml->getStringAttribute("presetBaseline");
        Values values;
        if (!restoreAudioState(*xml,values)) return;
        language.store(locale);
        const juce::ScopedLock lock(presetLock);
        // A project carries only a display name. Never trust it as a path or
        // as proof that an existing file in this user's library is unchanged.
        savedVersion = {};
        presetName = baseline.isNotEmpty() && baseline.length()<=16 && baseline.containsOnly("0123456789abcdefABCDEF")
                   ? name : juce::String();
        presetBaseline = presetName.isEmpty() ? defaultBaseline : (juce::uint64)baseline.getHexValue64();
    }
}

juce::uint64 Processor::soundSignature(const Values& values) const
{
    // Compare parameter steps so that a round trip through normalised host
    // values or XML does not show a spurious edit.
    juce::uint64 signature = correction.info(irOn).signature;
    signature = signature * 1000003 + correction.info(ddcOn).signature;
    for (int i=0; i<numKeys; ++i)
        signature = signature * 1000003 + juce::roundToInt((values[i]-defs[i].min)/defs[i].step);
    return signature;
}

Processor::PresetStatus Processor::presetStatus() const
{
    // Avoid reading 358 values and locking the file model on each idle UI tick.
    // Use the revisions from before the snapshot so concurrent edits invalidate it.
    const auto parameters = parameterRevision.load(std::memory_order_acquire);
    const auto files = correction.revision.load();
    const juce::ScopedLock lock(presetLock);
    if (!lastSignature || lastSignature->parameters!=parameters || lastSignature->files!=files)
        lastSignature = SignatureCache{parameters,files,soundSignature(readValues())};
    return {presetName,lastSignature->signature!=presetBaseline};
}

void Processor::rememberPreset(const juce::File& file,const Values& values)
{
    const auto baseline = soundSignature(values);
    const auto version = PresetVersion::read(file);
    {
        const juce::ScopedLock lock(presetLock);
        presetName = file.getFileNameWithoutExtension();
        presetBaseline = baseline;
        savedVersion = version;
    }
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

bool Processor::isSavedVersion(const juce::File& file) const
{
    const auto version = PresetVersion::read(file);
    const juce::ScopedLock lock(presetLock);
    return version.id!=0 && savedVersion==version && presetName.equalsIgnoreCase(file.getFileNameWithoutExtension());
}

void Processor::renameCurrentPreset(const juce::String& from,const juce::String& to)
{
    {
        const juce::ScopedLock lock(presetLock);
        if (!presetName.equalsIgnoreCase(from)) return;
        presetName = to;
        if (to.isEmpty())
        {
            presetBaseline = defaultBaseline;
            savedVersion = {};
        }
    }
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

void Processor::swapTuning(Values& other)
{
    // Message thread only. Snapshot the departing slot, including any changes
    // from automation. Keep master routing, final gain and protection common.
    const auto current = readValues();
    ++tuningSequence;
    const juce::ScopeGuard finish { [this]{ ++tuningSequence; } };
    for (int i=0; i<numKeys; ++i)
    {
        const auto key = static_cast<Key>(i);
        if (key==bypass || key==mix || key==output || key==ceiling) continue;
        if (current[i]!=other[i]) setValue(state,key,other[i]);
    }
    other = current;
}

void Processor::restoreDefaults()
{
    auditionDry.store(false);
    auditionMono.store(false);
    for (int i=0; i<numKeys; ++i) setValue(state,(Key)i,defs[i].initial);
    correction.clear(irOn);
    correction.clear(ddcOn);
    {
        const juce::ScopedLock lock(presetLock);
        presetName.clear();
        presetBaseline = defaultBaseline;
        savedVersion = {};
    }
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

bool Processor::savePreset(const juce::File& file)
{
    const auto xml = audioStateXml();
    Values values;
    // XmlElement::writeTo(File) flushes a temporary file before replacing the destination.
    if (!xml || !validParameterData(*xml,state,values) || file.isDirectory()
        || !xml->writeTo(file,juce::XmlElement::TextFormat().withoutHeader())) return false;
    rememberPreset(file,values);
    return true;
}

bool Processor::loadPreset(const juce::File& file)
{
    juce::FileInputStream input(file);
    if (input.failedToOpen()) return false;
    const auto size = input.getTotalLength();
    if (size<=0 || size>maxPresetBytes) return false;

    juce::MemoryBlock data;
    if (input.readIntoMemoryBlock(data,size)!=(size_t)size) return false;
    const auto* bytes = static_cast<const char*>(data.getData());
    if (std::memchr(bytes,0,(size_t)size) || !juce::CharPointer_UTF8::isValidString(bytes,(int)size)) return false;
    // Bound the tree before parsing. Allow a declaration, one root and a pair of tags per parameter.
    if (std::count(bytes,bytes+size,'<')>2*numKeys+3) return false;
    const auto text = juce::String::fromUTF8(bytes,(int)size).trim();
    const auto endTag = "</"+state.state.getType().toString()+">";
    if (text.contains("<!") || !text.endsWith(endTag) || text.indexOf(endTag)!=text.length()-endTag.length()) return false;
    auto xml = juce::parseXML(text);
    Values values;
    if (!xml || !restoreAudioState(*xml,values)) return false;

    auditionDry.store(false);
    auditionMono.store(false);
    rememberPreset(file,values);
    return true;
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new viperhost::Processor(); }
