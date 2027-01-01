#include "Processor.h"
#include "EffectBrowser.h"
#include "Listening.h"
#include "OutputCard.h"
#include "CompressionCards.h"
#include "CorrectionCard.h"
#include "PadCard.h"
#include "PresetMenu.h"
#include "Spectrum.h"
#include "TuningCompare.h"
#include <viper/utils/MultiBiquad.h>
#include <viper/utils/MinPhaseIIRCoeffs.h>
#include <chrono>
#include <complex>
#include <iostream>
#include <stdexcept>

namespace
{
using namespace viperhost;
using namespace juce;

void check(bool ok, const String& message)
{
    if (!ok) throw std::runtime_error(message.toStdString());
}

void impulse(Processor& fx, int channels, bool bypassed, float expected)
{
    MidiBuffer midi;
    int offset = 0;
    for (int n : { 0, 1, 7, 127, 63, 120, 511, 4096, 8193 })
    {
        AudioBuffer<float> samples(channels,n);
        samples.clear();
        if (n && !offset) samples.setSample(0,0,0.25f);
        if (bypassed) fx.processBlockBypassed(samples,midi);
        else fx.processBlock(samples,midi);
        for (int i = 0; i < n; ++i)
        {
            const float reference = offset+i == 256 ? expected : 0;
            check(std::abs(samples.getSample(0,i) - reference) < 1.0e-5f, "Impulse at " + String(offset+i));
            if (channels == 2) check(samples.getSample(1,i) == 0, "Channel leak");
        }
        offset += n;
    }
}

float tone(Processor& fx, int hz)
{
    MidiBuffer midi;
    int pos = 0;
    float peak = 0;
    for (int pass = 0; pos < hz / 2; ++pass)
    {
        const int n = pass%2 ? 503 : 613;
        AudioBuffer<float> audio(2,n);
        for (int i = 0; i < n; ++i)
        {
            const double phase = (pos+i) * MathConstants<double>::twoPi / hz;
            audio.setSample(0,i,(float)(0.12*std::sin(42*phase) + 0.07*std::sin(1300*phase)));
            audio.setSample(1,i,(float)(0.08*std::sin(63*phase) + 0.04*std::cos(8000*phase)));
        }
        fx.processBlock(audio,midi);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const auto v = std::abs(audio.getSample(ch,i));
                if (!std::isfinite(v) || v > 1.0001f) check(false, "Out of range audio");
                if (pos > hz/3) peak = std::max(peak,v);
            }
        pos += n;
    }
    return peak;
}

void defaults(State& state)
{
    for (int i=0;i<numKeys;++i) setValue(state,(Key)i,defs[i].initial);
}

void defaultTests(Processor& fx)
{
    static_assert(numKeys==358);
    auto v = fx.readValues();
    int switches = 0;
    StringArray ids;
    for (int i=0; i<numKeys; ++i)
    {
        const auto& d = defs[i];
        check(!ids.contains(d.id),"Duplicate parameter " + String(d.id));
        ids.add(d.id);
        auto* p = fx.state.getParameter(d.id);
        // The state adapter leaves raw values unsnapped on construction.
        // A skewed frequency can be a few float ULPs off its integer Hz.
        check(p && std::abs(v[i]-d.initial)<std::max(1.0e-5f, d.step*0.01f)
                && std::abs(p->convertFrom0to1(p->getDefaultValue())-d.initial)<0.0001f,
              "Initial or reset value mismatch " + String(d.id) + " at " + String(v[i],7));
        if (d.kind==Definition::toggle)
        {
            ++switches;
            check(v[i]==0 && p->getDefaultValue()==0,"Switch on at startup " + String(d.id));
        }
        if (graphicGain((Key)i)) check(v[i]==0,"Non-zero EQ level " + String(d.id));
        v[i] = p->getNormalisableRange().snapToLegalValue(v[i]);
    }

    check(switches==69 && v[mix]==100 && v[output]==0 && v[ceiling]==0
          && v[leftGain]==0 && v[rightGain]==0 && v[pan]==0,"Initial signal path");
    check(v[irCross]==0 && v[vheLevel]==0 && v[eqBands]==0,"Correction or EQ defaults");
    check(v[bassFreq]==60 && v[monoFreq]==60 && v[bassGain]==0.5f && v[monoGain]==0.5f
          && v[psyCut]==80 && v[psyIntensity]==50 && v[psyOriginal]==100,"ViPER bass defaults");
    check(v[xLow]==500 && v[yLow]==40 && v[yHigh]==80
          && v[sideLow]==90 && v[sideHigh]==90 && v[strength]==3,"Dynamic system defaults");
    check(v[spectrumFreq]==7600 && v[exciter]==1 && v[clarityGain]==0.5f && v[tubeDrive]==50
          && v[tubeMix]==30 && v[room]==50 && v[damp]==50 && v[width]==100
          && v[wet]==17 && v[reverbDry]==50,"Tone and reverb defaults");
    check(v[lowWidth]==100 && v[midWidth]==100 && v[highWidth]==100 && v[curePreset]==0
          && v[delayMs]==5 && v[depth]==200 && v[centre]==1 && v[widen]==0,"Spatial defaults");
    check(v[target]==-14 && v[maxGain]==6 && v[lufsSpeed]==1 && v[playMax]==2
          && v[playStrength]==1 && v[playLevel]==100,"Level defaults");
    check(v[dynamicBands]==2 && v[multiBands]==0 && v[triRatio]==2,"Initial band configuration");
    constexpr int frequencies[] {60,150,400,800,1600,3200,6400,12800,16000,20000};
    for (int i=0; i<10; ++i)
    {
        const auto get = [&](Key k) { return v[dynamicKey(i,k)]; };
        check(get(filterType)==0 && get(filterFreq)==frequencies[i] && get(filterQ)==(i==2 ? 1.5f : 1)
              && get(filterGain)==0 && get(filterThreshold)==-20 && get(filterAttack)==10
              && get(filterRelease)==100,"Dynamic EQ defaults band "+String(i+1));
    }
    for (int i=-1; i<5; ++i)
    {
        const auto keys = i<0 ? fetKeys : multiKeys[i];
        const auto get = [&](Key k) { return v[keys.field(k)]; };
        check(v[keys.threshold]==-18 && v[keys.ratio]==(i<0 ? 3 : 2)
              && v[keys.attack]==(i<0 ? 20 : 1) && v[keys.release]==(i<0 ? 50 : 100)
              && get(fetMaxAttack)==(i<0 ? 80 : 44) && get(fetMaxRelease)==(i<0 ? 100 : 200)
              && get(fetKnee)==0 && get(fetKneeMulti)==2 && get(fetGain)==0
              && get(fetAdapt)==2 && get(fetCrest)==100
              && std::abs(get(fetSlope)-(1/v[keys.ratio]-1))<=0.0051f,
              "Compressor defaults " + String(defs[keys.ratio].name));
    }
}

void audioTests(Processor& fx)
{
    check(fx.getParameters().size() == numKeys, "Parameter count");
    check(fx.getBypassParameter() == fx.state.getParameter("bypass"), "Host bypass not connected");
    const auto mono = AudioChannelSet::mono();
    const auto stereo = AudioChannelSet::stereo();
    check(fx.isBusesLayoutSupported({{mono},{mono}}), "Mono rejected");
    check(fx.isBusesLayoutSupported({{stereo},{stereo}}), "Stereo rejected");
    check(!fx.isBusesLayoutSupported({{stereo},{mono}}), "Unequal channels");
    // A fresh instance must use the same 0 dB ceiling as one restored to 0 dB.
    fx.prepareToPlay(48000,512);
    const auto fullScale = [&]()
    {
        AudioBuffer<float> samples(2,512);
        samples.clear();
        samples.setSample(0,0,1.0f);
        MidiBuffer midi;
        fx.processBlock(samples,midi);
        return samples.getSample(0,fx.getLatencySamples());
    };
    const float fresh = fullScale();
    setValue(fx.state,ceiling,-6);
    fx.reset();
    check(std::abs(fullScale()-Decibels::decibelsToGain(-6.0f))<1.0e-6f,"Lowered limiter ceiling");
    setValue(fx.state,ceiling,0);
    fx.reset();
    check(fresh==1.0f && fullScale()==fresh,"Fresh 0 dB ceiling differs from reset");
    for (int hz : { 32000, 44100, 48000, 88200, 96000, 176400, 192000 })
    {
        fx.prepareToPlay(hz,128);
        check(fx.getLatencySamples() == 256, "Latency");
        impulse(fx,2,false,0.25f);
        fx.reset();
        impulse(fx,1,false,0.25f);
        setValue(fx.state,output,-6);
        fx.reset();
        impulse(fx,2,true,0.25f);
        setValue(fx.state,bypass,1);
        fx.reset();
        impulse(fx,2,false,0.25f);
        setValue(fx.state,bypass,0);
        setValue(fx.state,mix,50);
        fx.reset();
        impulse(fx,2,false,hz < 44100 ? 0.25f : 0.125f*(1.0f+Decibels::decibelsToGain(-6.0f)));
        defaults(fx.state);
        if (hz >= 44100)
        {
            setValue(fx.state,bassOn,1);
            fx.reset();
            check(tone(fx,hz)>0.21f,"Bass boost failed");
        }
        defaults(fx.state);
        fx.releaseResources();
        std::cout << hz << " Hz passed" << std::endl;
    }

    fx.prepareToPlay(48000,512);
    for (int i = 0; i < numKeys; ++i)
    {
        if (defs[i].kind != Definition::toggle || i == bypass) continue;
        defaults(fx.state);
        setValue(fx.state,(Key)i,1);
        fx.reset();
        float peak = tone(fx,48000);
        check(peak > 0.001f, String("Silent effect ") + defs[i].id);
        std::cout << defs[i].id << " peak " << peak << std::endl;
    }
    for (int i = 0; i < numKeys; ++i)
    {
        if (i == bypass) continue;
        auto* p = fx.state.getParameter(defs[i].id);
        p->setValueNotifyingHost(1.0f);
    }
    const auto extreme = fx.readValues();
    MemoryBlock saved;
    fx.getStateInformation(saved);
    defaults(fx.state);
    fx.setStateInformation(saved.getData(),(int)saved.getSize());
    check(fx.readValues() == extreme, "State mismatch");
    fx.setStateInformation("bad",3);
    check(fx.readValues() == extreme, "Invalid state changed parameters");
    tone(fx,48000);

    defaults(fx.state);
    auto xml = AudioProcessor::getXmlFromBinary(saved.getData(),(int)saved.getSize());
    check(xml != nullptr, "Invalid saved state");
    xml->setAttribute("editorLanguage",2);
    const auto current = fx.readValues();
    for (int version : {0,1,2})
    {
        if (version == 0) xml->removeAttribute("parameterVersion");
        else xml->setAttribute("parameterVersion",version);
        MemoryBlock unsupported;
        AudioProcessor::copyXmlToBinary(*xml,unsupported);
        fx.setStateInformation(unsupported.getData(),(int)unsupported.getSize());
        check(fx.readValues() == current && fx.language.load() == 0, "Unsupported state changed settings");
    }
    xml->setAttribute("parameterVersion",3);
    auto* bank = xml->getChildByAttribute("id","eqBands");
    check(bank && bank->hasTagName("PARAM"),"Missing bank in saved state");
    for (const auto* invalid : {"NaN","-inf","1e500","3x","","4","-1","0.5","+-0"})
    {
        bank->setAttribute("value",invalid);
        MemoryBlock corrupt;
        AudioProcessor::copyXmlToBinary(*xml,corrupt);
        const auto revision = fx.correction.revision.load();
        fx.setStateInformation(corrupt.getData(),(int)corrupt.getSize());
        check(fx.readValues()==current && fx.language.load()==0 && fx.correction.revision.load()==revision,
              "Corrupt state changed settings");
    }
    bank->setAttribute("value",0);
    for (const auto* id : {"unknown","output",""})
    {
        bank->setAttribute("id",id);
        MemoryBlock corrupt;
        AudioProcessor::copyXmlToBinary(*xml,corrupt);
        fx.setStateInformation(corrupt.getData(),(int)corrupt.getSize());
        check(fx.readValues()==current && fx.language.load()==0,"Unknown or duplicate parameter accepted");
    }
    fx.reset();
    AudioBuffer<float> buf(2,1024);
    buf.clear();
    buf.setSample(0,0,std::numeric_limits<float>::quiet_NaN());
    buf.setSample(1,1,std::numeric_limits<float>::infinity());
    MidiBuffer midi;
    fx.processBlock(buf,midi);
    check(std::isfinite(buf.getSample(0,256)) && std::isfinite(buf.getSample(1,257)), "Non-finite samples");

    for (int shape : {1, 2})
        for (float db : {12.0f, -12.0f})
        {
            defaults(fx.state);
            setValue(fx.state,dynamicEqOn,1);
            setValue(fx.state,filterType,(float)shape);
            setValue(fx.state,filterQ,8);
            setValue(fx.state,filterGain,db);
            setValue(fx.state,filterThreshold,-80);
            fx.prepareToPlay(48000,512);
            check(tone(fx,48000)>0.001f, "Silent dynamic shelf at Q=8, gain=" + String(db));
            check(fx.readValues()[filterQ]==8, "Shelf changed the host Q value");
        }
    defaults(fx.state);
}

void limiterTests()
{
    // Independent reference: rescan the entire lookahead for every output.
    OutputLimiter limiter;
    Random rng(756);
    float error = 0;
    for (int rate : {44100,48000,88200,96000,176400,192000})
    {
        const int count = rate / 3;
        const float release = 1.0f-std::exp(-1.0f/(0.080f*rate));
        limiter.prepare(rate);
        std::array<float,Processor::latency> window {};
        float envelope = 1;
        for (int i=0; i<count; ++i)
        {
            const float gate = (i/199)%2 ? 1.0f : 0.375f;
            limiter.setCeiling(gate);
            float x = (rng.nextFloat()-0.5f)*((i/1024)%2 ? 0.2f : 3.0f);
            if (i%2048==255 || i%2048==256) x = -4.0f;
            if (i%2048==0) x = std::numeric_limits<float>::infinity();
            float peak = 0;
            for (float y : window) peak = std::max(peak,std::abs(y));
            envelope = std::min(peak>gate ? gate/peak : 1.0f,envelope+release*(1-envelope));
            const float expected = window[i%window.size()]*envelope;
            window[i%window.size()] = std::isfinite(x) ? x : 0;
            const float actual = limiter.process(x);
            check(std::isfinite(actual) && std::abs(actual)<=gate+1.0e-6f,"Limiter exceeded ceiling");
            error = std::max(error,std::abs(expected-actual));
        }
    }
    check(error<1.0e-6f,"Limiter differs from sliding peak reference");
    for (int rate : {44100,48000,96000,192000})
    {
        limiter.prepare(rate);
        limiter.setCeiling(1.0f);
        limiter.process(4.0f);
        for (int i=0; i<Processor::latency; ++i) limiter.process(0.25f);
        check(limiter.takeReduction()==0.75f && limiter.takeReduction()==0,"Reduction peak drain");
        float level = 0;
        for (int i=0; i<rate*80/1000; ++i) level = limiter.process(0.25f);
        check(std::abs(level/0.25f-(1.0f-0.75f/std::exp(1.0f)))<0.0004f,"Release time at "+String(rate));
    }
    std::cout << "Limiter vs full-window scan, max error " << error << std::endl;
}

void gainAutomationTests(Processor& fx)
{
    defaults(fx.state);
    fx.prepareToPlay(48000,512);
    MidiBuffer midi;
    MemoryBlock unity;
    fx.getStateInformation(unity);
    constexpr int ramp = 720; // 15 ms at 48 kHz
    constexpr int length = ramp+Processor::latency+300;
    const float target = Decibels::decibelsToGain(-18.0f);
    for (int chunk : {512,37,1})
    {
        fx.reset();
        setValue(fx.state,output,-18);
        AudioBuffer<float> audio(2,length);
        for (int ch=0; ch<2; ++ch)
            std::fill_n(audio.getWritePointer(ch),length,0.25f);
        for (int pos=0; pos<length; pos+=chunk)
        {
            AudioBuffer<float> view(audio.getArrayOfWritePointers(),2,pos,std::min(chunk,length-pos));
            fx.processBlock(view,midi);
        }
        float error = 0;
        for (int i=0; i<length; ++i)
        {
            const int t = i-Processor::latency;
            const float expected = t<0 ? 0 : 0.25f*(1+(target-1)*std::min(1.0f,(t+1)/(float)ramp));
            for (int ch=0; ch<2; ++ch)
                error = std::max(error,std::abs(audio.getSample(ch,i)-expected));
        }
        check(error<5.0e-6f,"Output ramp error "+String(error,8)+" at block size "+String(chunk));

        // Restore with playback running, without a host reset.
        fx.setStateInformation(unity.getData(),(int)unity.getSize());
        std::fill_n(audio.getWritePointer(0),length,0.25f);
        fx.processBlock(audio,midi);
        check(std::abs(audio.getSample(0,length-1)-0.25f)<1.0e-6f,"Live restore missed output gain");
    }

    setValue(fx.state,output,6);
    setValue(fx.state,channelOn,1);
    setValue(fx.state,pan,25);
    setValue(fx.state,leftGain,-6);
    setValue(fx.state,rightGain,3);
    setValue(fx.state,ceiling,-6);
    fx.reset();
    AudioBuffer<float> audio(2,512);
    audio.clear();
    audio.setSample(0,0,0.5f);
    audio.setSample(1,0,0.5f);
    fx.processBlock(audio,midi);
    check(std::abs(audio.getSample(0,Processor::latency)-0.375f)<1.0e-6f
          && std::abs(audio.getSample(1,Processor::latency)-Decibels::decibelsToGain(-6.0f))<1.0e-6f,
          "Gain and pan must precede independent lookahead limiters");
    defaults(fx.state);
    fx.reset();
    audio.clear();
    audio.setSample(0,0,1.0e9f);
    fx.processBlock(audio,midi);
    check(std::abs(audio.getSample(0,Processor::latency)-1.0f)<1.0e-6f,"Wet endpoint lost limiter output");
    std::cout << "Sample-accurate output ramp, live restore, pan and limiter passed" << std::endl;
}

void channelAutomationTests(Processor& fx)
{
    MidiBuffer midi;
    for (int rate : {44100,48000,192000})
    {
        defaults(fx.state);
        fx.prepareToPlay(rate,512);
        const int ramp = int(0.015*rate);
        const int turn = ramp/3;
        const int off = turn+ramp+13;
        const int length = off+ramp+Processor::latency+3;
        AudioBuffer<float> audio(2,length);
        for (int ch=0; ch<2; ++ch)
            std::fill_n(audio.getWritePointer(ch),length,0.125f);
        // Enable at hard right, reverse before reaching it, then disable.
        // Changing the limiter midway must not restart an ongoing ramp.
        setValue(fx.state,channelOn,1);
        setValue(fx.state,pan,100);
        setValue(fx.state,rightGain,-6);
        const auto render = [&](int start,int end)
        {
            constexpr int chunks[] {1,37,512,9,63};
            for (int i=0; start<end; ++i)
            {
                const int n = std::min(end-start,chunks[i%std::size(chunks)]);
                AudioBuffer<float> view(audio.getArrayOfWritePointers(),2,start,n);
                fx.processBlock(view,midi);
                start += n;
            }
        };
        render(0,turn);
        setValue(fx.state,pan,-100);
        setValue(fx.state,leftGain,3);
        setValue(fx.state,output,-3);
        render(turn,turn+57);
        setValue(fx.state,ceiling,-3);
        render(turn+57,off);
        setValue(fx.state,channelOn,0);
        render(off,length);
        float error = 0;
        for (int ch=0; ch<2; ++ch)
        {
            const float first = ch ? Decibels::decibelsToGain(-6.0f) : 0.0f;
            const float second = ch ? 0.0f : 1.0f;
            const float last = Decibels::decibelsToGain(-3.0f);
            const auto interpolate = [ramp](float a,float b,int n)
            {
                return a+(b-a)*std::min(1.0f,n/(float)ramp);
            };
            const float pivot = interpolate(1,first,turn);
            for (int i=0; i<length; ++i)
            {
                const int n = i-Processor::latency+1;
                const float expected = n<=0 ? 0 : n<=turn ? interpolate(1,first,n)
                                     : n<=off ? interpolate(pivot,second,n-turn)
                                              : interpolate(second,last,n-off);
                const float delta = std::abs(audio.getSample(ch,i)-0.125f*expected);
                check(std::isfinite(delta),"Non-finite channel gain");
                error = std::max(error,delta);
            }
        }
        check(error<1.5e-5f,"Channel ramp error "+String(error,8)+" at "+String(rate)+" Hz");
    }
    // Cross both edges of host bypass with an impulse still in flight.
    // The panned wet channel must be silent, the dry channel unattenuated.
    defaults(fx.state);
    setValue(fx.state,channelOn,1);
    setValue(fx.state,pan,100);
    fx.reset();
    AudioBuffer<float> block(2,Processor::latency);
    for (int i=0; i<3; ++i)
    {
        block.clear();
        for (int ch=0; ch<2; ++ch) block.setSample(ch,13,0.125f*(i+1));
        if (i==1) fx.processBlockBypassed(block,midi);
        else fx.processBlock(block,midi);
        check(block.getSample(0,13)==(i==1 ? 0.125f : 0.0f)
              && block.getSample(1,13)==i*0.125f,"Delay mismatch across host bypass");
    }

    // Leave and re-enter the fully wet path, with both transitions ending
    // inside a block. Only the delayed dry path carries the left channel.
    fx.prepareToPlay(48000,256);
    std::fill_n(block.getWritePointer(0),block.getNumSamples(),0.125f);
    block.clear(1,0,block.getNumSamples());
    fx.processBlock(block,midi);
    for (int targetMix : {0,100})
    {
        setValue(fx.state,mix,(float)targetMix);
        for (int n=0; n<1024; n+=block.getNumSamples())
        {
            std::fill_n(block.getWritePointer(0),block.getNumSamples(),0.125f);
            block.clear(1,0,block.getNumSamples());
            fx.processBlock(block,midi);
            for (int i=0; i<block.getNumSamples(); ++i)
            {
                const float t = std::min(1.0f,(n+i+1)/720.0f);
                const float expected = targetMix ? 1.0f-t : t;
                check(std::abs(block.getSample(0,i)-0.125f*expected)<2.0e-6f,"Mix transition");
            }
        }
    }
    defaults(fx.state);
    std::cout << "Channel gain, pan reversal and module switch ramps passed" << std::endl;
}

Component* find(Component& parent, const String& id)
{
    if (parent.getComponentID() == id) return &parent;
    for (auto* child : parent.getChildren())
        if (auto* result = find(*child,id)) return result;
    return nullptr;
}

void snapshot(Component& editor, const String& filename)
{
    const auto img = editor.createComponentSnapshot(editor.getLocalBounds());
    check(img.isValid(), "No snapshot");
    FileOutputStream stream(File::getCurrentWorkingDirectory().getChildFile(filename));
    check(stream.openedOk(), "Could not open snapshot");
    stream.setPosition(0);
    stream.truncate();
    check(PNGImageFormat().writeImageToStream(img,stream), "Could not encode PNG");
}

MouseEvent pointerAt(Component& c, Point<float> pos, int flags = ModifierKeys::leftButtonModifier)
{
    const auto now = Time::getCurrentTime();
    return {Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys(flags),1,0,0,0,0,&c,&c,now,pos,now,1,false};
}

struct GestureCount final : AudioProcessorParameter::Listener
{
    explicit GestureCount(AudioProcessorParameter& p) : parameter(p) { parameter.addListener(this); }
    ~GestureCount() override { parameter.removeListener(this); }
    void parameterValueChanged(int,float) override { if (starts != ends+1) unbracketed = true; }
    void parameterGestureChanged(int,bool begin) override { if (begin) ++starts; else ++ends; }
    bool complete(int n) const { return !unbracketed && starts == n && ends == n; }
    AudioProcessorParameter& parameter;
    int starts = 0, ends = 0;
    bool unbracketed = false;
};

void bindingTests(Processor& fx, Component& editor)
{
    defaults(fx.state);
    int toggles = 0, groups = 0, sliders = 0, points = 0, steps = 0;
    auto& graph = *dynamic_cast<ui::GraphicPlot*>(find(editor,"graphicPlot"));
    for (int i=0; i<numKeys; ++i)
    {
        const auto k = static_cast<Key>(i);
        const auto& d = defs[k];
        const String id(d.id);
        auto& param = *fx.state.getParameter(id);
        if (d.kind == Definition::knob)
        {
            const int last = roundToInt((d.max-d.min)/d.step);
            for (int j=0; j<=last; ++j)
            {
                const float value = d.min + d.step*j;
                const auto text = param.getText(param.convertTo0to1(value),32);
                const auto typed = parseValue(k,text);
                check(typed && std::abs(value-*typed)<0.0001f
                      && std::abs(param.convertFrom0to1(param.getValueForText(text))-value)<0.0001f,
                      "Value round trip " + id + " " + text);
                ++steps;
            }
        }
        auto* widget = find(editor,id);
        const auto matches = [&](float value){ return std::abs(fx.readValues()[k]-value) < 0.0001f; };
        if (d.kind == Definition::toggle)
        {
            ++toggles;
            auto* button = dynamic_cast<ui::Action*>(widget);
            check(button && button->getClickingTogglesState(),"Missing switch " + id);
            button->setToggleState(false,sendNotificationSync);
            button->setToggleState(true,sendNotificationSync);
            check(matches(1),"Switch write " + id);
            check(button->keyPressed(KeyPress(KeyPress::homeKey)) && matches(d.initial),"Switch reset " + id);
            button->setToggleState(true,sendNotificationSync);
            param.setValueNotifyingHost(0);
            check(!button->getToggleState(),"Switch automation " + id);
        }
        else if (d.kind == Definition::choice || k == psyOrder)
        {
            ++groups;
            const int count = k == psyOrder ? 4 : StringArray::fromTokens(d.items,"|","").size();
            check(param.isDiscrete() && param.getNumSteps() == count,"Host step count " + id);
            for (int index=0; index<count; ++index)
            {
                const auto part = id + (k == psyOrder && index == 0 ? String() : String(index));
                auto* item = dynamic_cast<ui::Action*>(find(editor,part));
                check(item && item->onClick && !item->getBounds().isEmpty(),"Missing option " + part);
                item->onClick();
                check(matches((float)index+d.min) && item->getToggleState(),"Select " + part);
                param.setValueNotifyingHost(index == 0 ? 1.0f : 0.0f);
                check(!item->getToggleState(),"Choice automation " + part);
                check(item->keyPressed(KeyPress(KeyPress::homeKey)) && matches(d.initial),
                      "Reset choice with Home " + part);
            }
        }
        else if (graphicGain(k))
        {
            ++points;
            for (int b=0; b<4; ++b)
                if (k>=graphicBanks[b].start && k<graphicBanks[b].start+graphicBanks[b].size)
                    setValue(fx.state,eqBands,(float)b);
            const int n = k-graph.grid.start;
            auto* field = dynamic_cast<Label*>(find(editor,"graphicValue"));
            check(field && field->isEditableOnSingleClick() && graph.getWantsKeyboardFocus(),"Graph input "+id);
            graph.mouseDown(pointerAt(graph,{graph.point(n).x,graph.plot().getBottom()+14}));
            check(graph.keyAt(graph.selected)==k && matches(0),"Select graph band "+id);
            param.setValueNotifyingHost(1);
            check(field->getText()==d.format(12) && graph.point(n).y==graph.yFor(12),"Graph automation "+id);
            GestureCount changes(param);
            field->setText("-12 dB",sendNotificationSync);
            check(matches(-12),"Type gain "+id);
            field->setText("1..2",sendNotificationSync);
            check(matches(-12) && field->getText()==d.format(-12),"Invalid gain "+id);
            graph.keyPressed(KeyPress(KeyPress::upKey));
            check(matches(-11.9f),"Graph keyboard "+id);
            graph.mouseWheelMove(pointerAt(graph,graph.point(n),ModifierKeys::shiftModifier),{0,1,false,false,false});
            check(matches(-11.8f),"Graph wheel "+id);
            graph.mouseDoubleClick(pointerAt(graph,graph.point(n)));
            check(matches(0) && changes.complete(4),"Graph gestures "+id);
        }
        else
        {
            ++sliders;
            // Put adjacent splits at the ends to exercise the full legal range
            // of each local editor without crossing a neighbouring band.
            if (k>=split3a && k<=split5d)
            {
                const int n = k<split5a ? 3 : 5;
                for (int j=0; j<n-1; ++j)
                {
                    const auto other = crossoverKey(n,j);
                    if (other!=k) setValue(fx.state,other,other<k ? defs[other].min : defs[other].max);
                }
            }
            auto* slider = dynamic_cast<Slider*>(widget);
            auto* field = dynamic_cast<Label*>(find(editor,id+"Value"));
            check(slider && field && field->isEditableOnSingleClick() && slider->getWantsKeyboardFocus(),
                  "Missing slider or editable value " + id);
            const bool vertical = k==sideLow || k==sideHigh
                || (k>=lowThreshold && k<=highThreshold) || k==lowMidThreshold || k==highMidThreshold || k==fetThreshold;
            const bool horizontal = k==psyOriginal || k==mix || k==output || k==leftGain || k==rightGain || k==wet || k==reverbDry
                || k==pan || k==irCross;
            check(slider->isVertical()==vertical && slider->isHorizontal()==horizontal,"Slider type " + id);
            check(slider->getBounds().getIntersection(field->getBounds()).isEmpty(),"Value overlaps slider " + id);
            double previous = -1;
            for (int j=0; j<=100; ++j)
            {
                const auto proportion = j*0.01;
                const auto v = slider->proportionOfLengthToValue(proportion);
                const auto back = slider->valueToProportionOfLength(v);
                check(back>previous && std::abs(proportion-back)<1.0e-5,"Travel " + id);
                previous = back;
            }
            param.setValueNotifyingHost(1);
            check(std::abs(slider->getValue()-d.max)<0.0001,"Slider automation " + id);
            field->setText(d.format(d.min),sendNotificationSync);
            check(matches(d.min),"Type minimum " + id);
            const auto shown = field->getText();
            field->setText("1..2",sendNotificationSync);
            check(matches(d.min) && field->getText()==shown,"Invalid input " + id);
            {
                GestureCount changes(param);
                check(slider->keyPressed(KeyPress(KeyPress::upKey)) && matches(d.min+d.step),"Key step " + id);
                slider->mouseWheelMove(pointerAt(*slider,{},ModifierKeys::shiftModifier),{0,1,false,false,false});
                check(matches(d.min+2*d.step) && changes.complete(2),"Fine wheel gesture " + id);
            }
            slider->mouseDoubleClick(pointerAt(*slider,{}));
            check(matches(d.initial),"Reset " + id);
        }
        setValue(fx.state,k,d.initial);
    }
    std::cout << toggles << " switches, " << groups << " segmented selectors and "
              << sliders << " controls and " << points << " curve points passed bidirectional checks" << std::endl;
    defaults(fx.state);
    std::cout << steps << " numeric values passed text and host round trips" << std::endl;
}

void inputTests(Processor& fx, Component& editor)
{
    const auto type = [&](Key k, const String& text, float expected)
    {
        auto* label = dynamic_cast<Label*>(find(editor,String(defs[k].id)+"Value"));
        label->showEditor();
        auto* ed = label->getCurrentTextEditor();
        check(ed != nullptr,"Cannot start editing " + String(defs[k].id));
        ed->setText(text,false);
        label->hideEditor(false);
        check(std::abs(fx.readValues()[k]-expected) < 0.0001f,"Text entry " + text);
    };
    type(output,u8"−4,25 dB",-4.2f);
    type(output,"19 dB",-4.2f);
    type(output,"-100 dB",-4.2f);
    type(pan,"L 37%",-37);
    type(pan,"R 82",82);
    type(pan,"L -37",82);
    type(fetRatio,"4.2 : 1",4.2f);
    type(fetRatio,"6:2",4.2f);
    type(fetRatio,"8:1garbage",4.2f);
    type(triRatio,u8"7：1",7);
    type(filterFreq,"2,5 kHz",2500);
    type(filterFreq,"1.234k",1234);
    type(filterFreq,"2 ms",1234);
    type(filterRelease,"0.145 s",145);
    for (int language=0; language<style::languageCount; ++language)
    {
        type(diffLP,"6.2k",6200);
        type(diffLP,style::translate(language,"state.off").toLowerCase(),0);
    }
    auto& hostFreq = *fx.state.getParameter("filterFreq");
    check(hostFreq.convertFrom0to1(hostFreq.getValueForText("1.234 kHz"))==1234,"Host frequency text");
    check(hostFreq.getValueForText("bad") == hostFreq.getValue(),"Invalid host input changed value");
    check(hostFreq.convertFrom0to1(0.5f)==1000,"Host frequency mapping changed");
    defaults(fx.state);
}

void responseTests()
{
    for (double sampleRate : {44100.0,96000.0,192000.0})
        for (int shape : {0,1,2})
            for (float db : {-9.0f,6.0f})
            {
                const double q = 1.5;
                ui::FilterResponse curve(shape,sampleRate,3000,db,q);
                MultiBiquad filter;
                const MultiBiquad::FilterType types[] { MultiBiquad::PEAK,MultiBiquad::LOW_SHELF,MultiBiquad::HIGH_SHELF };
                for (double hz : {100.0,3000.0,12000.0,20000.0})
                {
                    filter.Reset();
                    filter.RefreshFilter(types[shape],db,3000,(uint32_t)sampleRate,(float)q,false);
                    std::complex<double> response {};
                    for (int i=0; i<2048; ++i)
                        response += filter.ProcessSample(i==0 ? 1 : 0)
                                  * std::polar(1.0,-MathConstants<double>::twoPi*i*hz/sampleRate);
                    check(std::abs(20*std::log10(std::abs(response))-curve.decibels(hz)) < 0.001,
                          "Plot differs from ViPER filter " + String(shape) + " at " + String(hz));
                }
            }
}

void plotTests(Processor& fx, Component& editor)
{
    auto* plot = dynamic_cast<ui::FilterPlot*>(find(editor,"filterPlot"));
    auto* q = dynamic_cast<Slider*>(find(editor,"filterQ"));
    auto* qText = dynamic_cast<Label*>(find(editor,"filterQValue"));
    check(plot && q && qText,"No filter plot");
    check(std::abs(plot->xFor(2000)-2*plot->xFor(200)+plot->xFor(20))<0.001f,"Log frequency spacing");
    setValue(fx.state,filterQ,8);
    for (float shape : {1.0f,2.0f})
    {
        setValue(fx.state,filterType,shape);
        check(q->getMaximum()==5 && q->getValue()==5 && qText->getText()=="5.0","Shelf range");
        check(fx.readValues()[filterQ]==8,"Editor overwrote Q");
        qText->setText("6.0",sendNotificationSync);
        check(qText->getText()=="5.0" && fx.readValues()[filterQ]==8,"Out-of-range shelf input lost peak Q");
        setValue(fx.state,filterType,0);
        check(q->getValue()==8 && q->getMaximum()==8,"Peak Q restoration");
    }
    setValue(fx.state,filterQ,1);
    plot->mouseWheelMove(pointerAt(*plot,{},0),{0,1,false,false,false});
    check(std::abs(fx.readValues()[filterQ]-1.1f)<0.0001f,"Plot wheel");
    GestureCount x(*fx.state.getParameter("filterFreq")), y(*fx.state.getParameter("filterGain"));
    auto drag = pointerAt(*plot,{plot->xFor(200),plot->yFor(6)});
    plot->mouseDown(drag);
    plot->mouseDrag(drag);
    plot->mouseUp(drag);
    check(fx.readValues()[filterFreq]==200 && std::abs(fx.readValues()[filterGain]-6)<0.0001f
          && x.complete(1) && y.complete(1),"Plot gesture");
    plot->mouseDoubleClick(drag);
    check(fx.readValues()[filterFreq]==60 && std::abs(fx.readValues()[filterGain])<0.0001f
          && x.complete(2) && y.complete(2),"Plot reset");
    for (auto corner : {Point<float>{-20,200},Point<float>{plot->getWidth()+20.0f,-20}})
    {
        const auto event = pointerAt(*plot,corner);
        plot->mouseDown(event);
        plot->mouseDrag(event);
        plot->mouseUp(event);
        const auto values = fx.readValues();
        check(values[filterFreq]==(corner.x<0 ? 20 : 20000) && values[filterGain]==(corner.x<0 ? -12 : 12),
              "Plot bounds");
    }
    check(x.complete(4) && y.complete(4),"Plot gesture boundaries");
    defaults(fx.state);
}

void layoutTests(Component& panel)
{
    const auto fits = [](const String& name, const Font& font, int width)
    {
        const auto used = GlyphArrangement::getStringWidth(font,name);
        check(used <= width+0.5f,"Text too wide: "+name+" "+String(used)+" / "+String(width));
    };
    for (auto* child : panel.getChildren())
    {
        if (auto* tab = dynamic_cast<ui::Action*>(child); tab && tab->row)
        {
            const float size = tab->getComponentID().startsWith("tab") ? (style::localeOf(*tab)==0 ? 16.5f : 14.5f) : 15.0f;
            fits(tab->getTitle(),style::font(size,true),tab->getWidth()-23-8);
            check(panel.getLocalBounds().contains(tab->getBounds()),"Tab outside editor "+tab->getTitle());
        }
        auto* card = dynamic_cast<ui::Card*>(child);
        if (card == nullptr || !card->isVisible()) continue;
        if (auto* split = dynamic_cast<ui::SplitCard*>(card)) layoutTests(*split);
        if (auto* eq = dynamic_cast<ui::GraphicCard*>(card))
        {
            for (auto* button : {&eq->undo,&eq->redo,&eq->flat})
                fits(button->getTitle(),style::font(13.5f,true),button->getWidth()-6);
            for (int i=0; i<eq->graph.grid.size; ++i)
            {
                fits(eq->graph.frequency(i),style::font(14.5f,true),87);
                fits(eq->graph.frequency(i)+"   -12.0 dB",style::font(13.5f,true),142);
            }
        }
        for (auto* a : card->getChildren())
        {
            if (!a->isVisible()) continue;
            if (auto* sw = dynamic_cast<ui::Switch*>(a); sw && sw->getWidth()>70)
                fits(sw->button.getTitle(),style::font(14,true),sw->getWidth()-48);
            check(card->getLocalBounds().contains(a->getBounds()),"Control outside card "+card->getName());
            for (auto* b : card->getChildren())
                check(!b->isVisible() || a==b || dynamic_cast<ui::BandPicker*>(a) || dynamic_cast<ui::BandPicker*>(b)
                      || !a->getBounds().intersects(b->getBounds()),"Overlapping controls "+ui::titleOf(card->key));
        }
        fits(style::tr(*card,ui::titleOf(card->key)),style::font(card->titleSize(),true),
             card->titleRight()-card->titleLeft()-4);
        if (card->caption.isNotEmpty()) fits(style::tr(*card,card->caption),style::font(14),card->getWidth()-20);
        if (card->choices && card->key != cureOn)
            for (auto* item : card->choices->items)
                fits(item->getTitle(),style::font(card->choices->textSize(),true),item->getWidth()-4);
        for (auto* field : card->controls)
        {
            if (!field->isVisible()) continue;
            const bool horizontal = field->slider.isHorizontal();
            const int width = horizontal ? field->number.getX()-8 : field->getWidth();
            const float size = horizontal ? (field->getWidth()<200 ? 13.5f : 15.0f)
                                          : field->slider.compact ? 13.5f : 14.5f;
            fits(field->displayName(),style::font(size,true),width);
            fits(field->number.getText(),field->number.getFont(),field->number.getWidth());
            for (auto end : {field->slider.getMinimum(),field->slider.getMaximum()})
            {
                const auto text = defs[field->key].format((float)end);
                fits(text,field->number.getFont(),field->number.getWidth());
            }
        }
    }
}

void spectrumTests(Processor& fx)
{
    using ui::Spectrum;
    defaults(fx.state);
    auto plot = std::make_unique<Spectrum>(fx.spectrum);
    MidiBuffer midi;
    const auto peak = [&](int ch)
    {
        int column = 0;
        for (int i=1; i<=Spectrum::width; ++i)
            if (plot->levelAt(ch,i)>plot->levelAt(ch,column)) column = i;
        return std::pair(Spectrum::frequency((float)column),plot->levelAt(ch,column));
    };
    const auto silent = [&] { return peak(0).second==Spectrum::floorDb && peak(1).second==Spectrum::floorDb; };
    check(silent(),"Initial spectrum");
    for (int hz : {32000,44100,48000,88200,96000,176400,192000})
    {
        setValue(fx.state,output,-6);
        fx.prepareToPlay(hz,512);
        const bool dry = hz==44100 || hz==32000;
        const bool mono = hz==88200;
        // Fill even the 8192-sample window at the 32 kHz dry-only rate.
        for (int pos=0; pos<std::max(8192,hz/5)+512;)
        {
            const int count = pos%2==0 ? 503 : 257;
            AudioBuffer<float> buf(mono ? 1 : 2,count);
            for (int i=0; i<count; ++i)
            {
                const double phase = (pos+i)*MathConstants<double>::twoPi/hz;
                buf.setSample(0,i,(float)(0.25*std::sin(70.3125*phase)));
                if (!mono) buf.setSample(1,i,(float)(0.125*std::sin(6000*phase)));
            }
            if (dry) fx.processBlockBypassed(buf,midi);
            else fx.processBlock(buf,midi);
            pos += count;
        }
        plot->update(hz);
        for (int ch=0; ch<2; ++ch)
        {
            const auto [frequency,db] = peak(ch);
            const bool bass = ch==0 || mono;
            const float expectedDb = Decibels::gainToDecibels(bass ? 0.25f : 0.125f) - (dry ? 0 : 6);
            const auto info = String(hz)+" Hz, ch "+String(ch)+": "+String(frequency)+" Hz, "+String(db)+" dBFS";
            check(std::abs(frequency/(bass ? 70.3125f : 6000.0f)-1)<0.05f,"Spectrum frequency "+info);
            check(std::abs(db-expectedDb)<0.1f,"Spectrum gain "+info);
        }
        if (!mono) check(plot->levelAt(1,roundToInt(Spectrum::columnFor(70)))<-70,"Spectrum crosstalk");
        if (hz==48000)
        {
            // Drain the processor's real output delay before simulating a paused host.
            AudioBuffer<float> tail(2,Processor::latency);
            tail.clear();
            fx.processBlock(tail,midi);
            plot->update(hz);
            for (int i=0; i<32; ++i) plot->update(hz);
            check(silent(),"Stale spectrum while paused");
            AudioBuffer<float> restart(2,512);
            restart.clear();
            fx.processBlock(restart,midi);
            check(restart.getMagnitude(0,512)==0,"Non-silent output on restart");
            plot->update(hz);
            check(silent(),"Old FFT window reappeared on restart");
            tone(fx,hz);
            plot->update(hz);
            check(!silent(),"No spectrum after restarting");
            AudioBuffer<float> zeros(2,12288);
            zeros.clear();
            fx.processBlock(zeros,midi);
            plot->update(hz);
            check(!silent(),"Spectrum should decay smoothly");
            for (int i=0; i<32; ++i) plot->update(hz);
            check(silent(),"Stale spectrum after stopping");
        }
        fx.reset();
        plot->update(hz);
        check(silent(),"Spectrum reset");
    }
    plot.reset();
    defaults(fx.state);
    fx.prepareToPlay(48000,512);
    std::cout << "Stereo and mono output spectra, gain, bypass, reset and decay passed" << std::endl;
}

void tapTests()
{
    SpectrumTap tap;
    AudioBuffer<float> input(1,21013), latest(2,8192);
    bool cleared = false;
    tap.push(input);
    check(!tap.readLatest(latest,cleared),"Tap active without editor");
    tap.setEnabled(true);
    for (int pass=0; pass<9; ++pass)
    {
        for (int i=0; i<input.getNumSamples(); ++i) input.setSample(0,i,(float)(pass*30000+i));
        tap.push(input);
        check(tap.readLatest(latest,cleared) && !cleared,"Missing FIFO window");
        for (int i=0; i<latest.getNumSamples(); ++i)
            for (int ch=0; ch<2; ++ch)
                check(latest.getSample(ch,i)==input.getSample(0,input.getNumSamples()-latest.getNumSamples()+i),
                      "FIFO wrap or mono copy");
        check(!tap.readLatest(latest,cleared),"Repeated FFT with stale samples");
    }
    for (int i=0; i<3; ++i) tap.push(input);
    check(!tap.readLatest(latest,cleared) && cleared,"Stalled reader retained stale samples");
    tap.push(input);
    check(tap.readLatest(latest,cleared),"Tap did not recover");
    tap.setEnabled(false);
    tap.setEnabled(true);
    check(!tap.readLatest(latest,cleared),"Reopened editor showed cached audio");
}

// Reproducible broadband test input for the actual output meters and analyser.
void previewAudio(Processor& fx)
{
    juce::Random random(42);
    MidiBuffer midi;
    AudioBuffer<float> buf(2,512);
    float low[2] {};
    for (int block=0; block<40; ++block)
    {
        for (int j=0; j<512; ++j)
            for (int ch=0; ch<2; ++ch)
            {
                const double t = (block*512+j)*MathConstants<double>::twoPi/48000;
                const float noise = random.nextFloat()-0.5f;
                low[ch] = 0.94f*low[ch]+0.06f*noise;
                buf.setSample(ch,j,(float)(0.64f*low[ch]+0.035f*noise
                    +0.12*std::sin((62+ch*22)*t)+0.052*std::cos((216+ch*65)*t)
                    +0.025*std::cos((850+ch*414)*t)+0.013*std::sin((4200-ch*900)*t)));
            }
        fx.processBlock(buf,midi);
    }
    for (int i=0; i<100 && fx.peaks[0].load()>0; ++i)
    {
        Thread::sleep(5);
        Timer::callPendingTimersSynchronously();
    }
    check(fx.peaks[0].load()==0,"Meter timer did not run");
}

#include "ConvolutionTests.inc"
#include "ParameterCoverage.inc"
#include "PresetTests.inc"
#include "InteractionTests.inc"
#include "MonitorTests.inc"
#include "ListeningTests.inc"

// Measure the editor work caused by a live analyser and meter refresh.
// Both use the same clip and software renderer for repeatable comparisons.
void statusBenchmark(Processor& fx)
{
    // Exercise the same query as the preset name and unsaved-change indicator.
    // Also include a continuously automated parameter, which invalidates the cache.
    for (const bool automate : {false,true})
    {
        constexpr int n = 25000;
        std::array<double,5> costs {};
        for (auto& cost : costs)
        {
            int edits = 0;
            const auto start = Time::getMillisecondCounterHiRes();
            for (int i=0;i<n;++i)
            {
                if (automate) setValue(fx.state,output,i%2 ? -1.0f : 0.0f);
                edits += fx.presetStatus().modified;
            }
            cost = 1.0e6*(Time::getMillisecondCounterHiRes()-start)/n;
            check(edits==(automate ? n/2 : 0),"Stale preset indicator");
        }
        std::sort(costs.begin(),costs.end());
        std::cout<<"preset "<<(automate ? "automated" : "idle")<<" "<<costs[2]<<" ns"<<std::endl;
    }
}

void editorBenchmark(Processor& fx)
{
    fx.prepareToPlay(48000,512);
    std::unique_ptr<AudioProcessorEditor> editor(fx.createEditorIfNeeded());
    auto& langs = *dynamic_cast<ComboBox*>(find(*editor,"language"));
    previewAudio(fx);
    Image frame(Image::RGB,editor->getWidth(),editor->getHeight(),true);
    for (int lang : {1,2,3})
    {
        langs.setSelectedId(lang,sendNotificationSync);
        for (bool full : {false,true})
        {
            const int n = full ? 8 : 32;
            std::array<double,5> costs;
            for (auto& cost : costs)
            {
                const auto start = Time::getMillisecondCounterHiRes();
                for (int i=0;i<n;++i)
                {
                    Graphics g(frame);
                    if (!full) g.reduceClipRegion(38,106,238,328);
                    editor->paintEntireComponent(g,false);
                }
                cost = (Time::getMillisecondCounterHiRes()-start)/n;
            }
            std::sort(costs.begin(),costs.end());
            std::cout<<"paint "<<lang<<" "<<(full ? "full" : "meters")<<" "<<costs[2]<<" ms"<<std::endl;
        }
    }
}

void languageTests()
{
    // Compare the embedded dictionaries directly so fallback cannot hide missing translations.
    const auto& base = style::translations(0);
    check(base.contains("language.name") && base.contains("state.off"),"Missing default translations");
    StringArray names;
    for (int i=0; i<style::languageCount; ++i)
    {
        const auto& entries = style::translations(i);
        for (const auto& [key,value] : entries)
        {
            check(base.contains(key),"Unexpected translation key "+key);
            check(value.trim().isNotEmpty(),"Empty translation for "+key);
        }
        check(entries.size()==base.size(),"Incomplete translations for language "+String(i));
        names.addIfNotAlreadyThere(entries.at("language.name"));
        check(style::translate(i,"1.25k")=="1.25k" && style::translate(i,{}).isEmpty(),
              "Literal label or empty hint changed");
    }
    check(names.size()==style::languageCount,"Duplicate language names");
    check(style::translate(-1,"language.name")==names[0]
          && style::translate(style::languageCount,"language.name")==names[0],"Invalid language fallback");
    for (int i=0; i<numKeys; ++i)
        if (!graphicGain(static_cast<Key>(i)))
            check(base.contains(defs[i].label),"Missing label for "+String(defs[i].id));
}

void editorTests(Processor& fx, bool screenshots)
{
    defaults(fx.state);
    fx.reset();
    std::unique_ptr<AudioProcessorEditor> editor(fx.createEditorIfNeeded());
    check(editor != nullptr, "Editor creation");
    auto* spectrum = dynamic_cast<ui::Spectrum*>(find(*editor,"outputSpectrum"));
    check(spectrum && spectrum->isVisible(),"Missing spectrum");
    if (screenshots) snapshot(*editor,"silence.png");
    previewAudio(fx);
    check(spectrum->levelAt(0,roundToInt(ui::Spectrum::columnFor(62)))>-25,"Spectrum timer or editor tap");
    auto* langs = dynamic_cast<ComboBox*>(find(*editor,"language"));
    check(langs && langs->getNumItems()==style::languageCount,"Missing languages");
    const auto before = fx.readValues();
    for (int i : {2,3,1})
    {
        langs->setSelectedId(i,sendNotificationSync);
        check(fx.language.load()==i-1 && before==fx.readValues(),"Language changed audio state");
        check(langs->getText()==style::translate(i-1,"language.name"),"Language menu label");
        check(spectrum->getTitle()==style::translate(i-1,"spectrum.title"),"Spectrum translation");
        if (screenshots) snapshot(*editor,"lang"+String(i)+".png");
    }
    MemoryBlock uiState;
    fx.language.store(2);
    fx.getStateInformation(uiState);
    fx.language.store(0);
    reachabilityTests(fx,*editor,screenshots);
    bindingTests(fx,*editor);
    inputTests(fx,*editor);
    responseTests();
    plotTests(fx,*editor);
    interactionTests(fx,*editor,screenshots);
    fx.setStateInformation(uiState.getData(), (int)uiState.getSize());
    check(fx.language.load()==2 && before==fx.readValues(), "Language state restore");
    fx.language.store(0);
    auto* order = dynamic_cast<Button*>(find(*editor,"psyOrder3"));
    check(order && order->onClick,"No order selector");
    order->onClick();
    check(fx.readValues()[psyOrder]==5,"Incorrect order mapping");
    auto* typed = dynamic_cast<Label*>(find(*editor,"bassFreqValue"));
    check(typed != nullptr,"No numeric input");
    typed->setText("87",sendNotificationSync);
    check(fx.readValues()[bassFreq]==87,"Typed value lost");
    setValue(fx.state,bassOn,1);
    setValue(fx.state,clarityOn,1);
    auto* frequency = find(*editor,"bassFreq");
    auto* sub = dynamic_cast<Button*>(find(*editor,"bassMode2"));
    check(frequency && sub && sub->onClick, "Bass mode controls");
    sub->onClick();
    check(!frequency->isEnabled() && fx.readValues()[bassMode] == 2, "Subwoofer frequency lock");
    typed->setText("73",sendNotificationSync);
    check(fx.readValues()[bassFreq]==87,"Edited locked frequency");
    setValue(fx.state,bassMode,0);
    check(frequency->isEnabled(), "Natural frequency unlock");
    if (screenshots)
    {
        previewAudio(fx);
        const auto hover = pointerAt(*spectrum,{63,95},0);
        spectrum->mouseMove(hover);
        snapshot(*editor,"hover.png");
        spectrum->mouseExit(hover);
    }
    for (int language : {2,3,1})
    {
        langs->setSelectedId(language,sendNotificationSync);
        auto& panel = *find(*editor,"tab0")->getParentComponent();
        for (const auto& view : editorViews)
        {
            selectView(fx,panel,view);
            layoutTests(panel);
            if (screenshots)
            {
                const auto prefix = language==1 ? String() : "lang"+String(language)+"-";
                const auto suffix = String(view.page)+view.suffix+".png";
                snapshot(*editor,prefix+"page"+suffix);
                editor->setSize(798,510);
                snapshot(*editor,prefix+"small"+suffix);
                editor->setSize(1064,680);
            }
        }
    }
    for (const auto& d : defs)
    {
        if (graphicGain(static_cast<Key>(&d-defs.data()))) continue; // Each point is hit-tested on its bank.
        const auto id = String(d.id) + (d.kind == Definition::choice ? "0" : "");
        auto* c = find(*editor,id);
        check(c && !c->getBounds().isEmpty(), "Missing or empty UI for " + id);
    }
    editor->setSize(798,510);
    if (screenshots) snapshot(*editor,"small.png");

    // The sample rate can change while the headphone controls are hidden.
    auto* vhe = find(*editor,"vheOn");
    auto* cure = find(*editor,"cureOn");
    auto* speaker = find(*editor,"speakerOn");
    check(vhe && cure && speaker,"Missing headphone or speaker controls");
    setValue(fx.state,vheOn,1);
    setValue(fx.state,cureOn,1);
    const auto enabled = fx.readValues();
    for (int rate : {96000,44100,48000})
    {
        fx.prepareToPlay(rate,512);
        previewAudio(fx);
        check(vhe->isEnabled()==(rate!=96000),"Headphone surround availability "+String(rate));
        check(cure->isEnabled() && speaker->isEnabled(),"Rate disabled unrelated effects");
        check(fx.readValues()==enabled,"Sample rate changed effect settings");
    }
    std::cout << "VHE, crossfeed and speaker controls passed sample rate changes" << std::endl;
    auto& master = *dynamic_cast<ui::ParameterSlider*>(find(*editor,"output"));
    GestureCount closing(*fx.state.getParameter("output"));
    const int precise = ModifierKeys::shiftModifier | ModifierKeys::leftButtonModifier;
    master.mouseDown(pointerAt(master,{12,9},precise));
    master.mouseDrag(pointerAt(master,{62,9},precise));
    editor.reset();
    check(closing.complete(1),"Closing the editor left a fine adjustment open");
    std::cout << "Editor, seven pages, nine views and " << numKeys << " parameter bindings passed" << std::endl;
}
}

int main(int argc, char** argv)
try
{
    juce::ScopedJuceInitialiser_GUI gui;
    viperhost::Processor processor;
    if (argc > 1 && juce::String(argv[1]) == "--benchmark-status")
    {
        statusBenchmark(processor);
        return 0;
    }
    if (argc > 1 && juce::String(argv[1]) == "--benchmark-ui")
    {
        editorBenchmark(processor);
        return 0;
    }
    if (argc > 1 && juce::String(argv[1]) == "--benchmark")
    {
        benchmark(processor);
        return 0;
    }
    if (argc > 1 && juce::String(argv[1]) == "--window")
    {
        presetEditorTests(true,true);
        listeningTests(true,true);
        return 0;
    }
    languageTests();
    defaultTests(processor);
    audioTests(processor);
    limiterTests();
    gainAutomationTests(processor);
    channelAutomationTests(processor);
    bassDefaultTests(processor);
    levelDefaultTests(processor);
    transparentEffectTests(processor);
    bankAudioTests(processor);
    fileTests(processor);
    presetTests();
    presetEditorTests(argc > 1 && juce::String(argv[1]) == "--screenshots");
    convolutionTests(processor);
    tapTests();
    spectrumTests(processor);
    spectrumAccuracyTests();
    stereoMonitorTests();
    listeningTests(argc > 1 && juce::String(argv[1]) == "--screenshots",false);
    editorTests(processor,argc > 1 && juce::String(argv[1]) == "--screenshots");
    processor.releaseResources();
    return 0;
}
catch (const std::exception& ex)
{
    std::cerr << ex.what() << std::endl;
    return 1;
}
