#include "Processor.h"
#include <iostream>
#include <stdexcept>

namespace
{
using namespace sakura;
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

void audioTests(Processor& fx)
{
    check(fx.getParameters().size() == numKeys, "Parameter count");
    check(fx.getBypassParameter() == fx.state.getParameter("bypass"), "Host bypass not connected");
    const auto mono = AudioChannelSet::mono();
    const auto stereo = AudioChannelSet::stereo();
    check(fx.isBusesLayoutSupported({{mono},{mono}}), "Mono rejected");
    check(fx.isBusesLayoutSupported({{stereo},{stereo}}), "Stereo rejected");
    check(!fx.isBusesLayoutSupported({{stereo},{mono}}), "Unequal channels");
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
    fx.reset();
    AudioBuffer<float> buf(2,1024);
    buf.clear();
    buf.setSample(0,0,std::numeric_limits<float>::quiet_NaN());
    buf.setSample(1,1,std::numeric_limits<float>::infinity());
    MidiBuffer midi;
    fx.processBlock(buf,midi);
    check(std::isfinite(buf.getSample(0,256)) && std::isfinite(buf.getSample(1,257)), "Non-finite samples");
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

void editorTests(Processor& fx, bool screenshots)
{
    defaults(fx.state);
    fx.reset();
    if (screenshots) tone(fx,48000);
    std::unique_ptr<AudioProcessorEditor> editor(fx.createEditorIfNeeded());
    check(editor != nullptr, "Editor creation");
    auto* langs = dynamic_cast<ComboBox*>(find(*editor,"language"));
    check(langs && langs->getNumItems()==3,"Missing languages");
    const auto before = fx.readValues();
    for (int i : {2,3,1})
    {
        langs->setSelectedId(i,sendNotificationSync);
        check(fx.language.load()==i-1 && before==fx.readValues(),"Language changed audio state");
        if (screenshots) snapshot(*editor,"lang"+String(i)+".png");
    }
    MemoryBlock uiState;
    fx.language.store(2);
    fx.getStateInformation(uiState);
    fx.language.store(0);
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
    auto* sub = dynamic_cast<Button*>(find(*editor,"bassMode1"));
    check(frequency && sub && sub->onClick, "Bass mode controls");
    sub->onClick();
    check(!frequency->isEnabled() && fx.readValues()[bassMode] == 1, "Subwoofer frequency lock");
    setValue(fx.state,bassMode,0);
    check(frequency->isEnabled(), "Natural frequency unlock");
    for (int i = 0; i < 6; ++i)
    {
        auto* tab = dynamic_cast<Button*>(find(*editor,"tab"+String(i)));
        check(tab && tab->onClick, "Missing tab");
        tab->onClick();
        check(tab->getToggleState(), "Tab not active");
        if (screenshots) snapshot(*editor,"page"+String(i)+".png");
    }
    for (const auto& d : defs)
    {
        const auto id = String(d.id) + (d.kind == Definition::choice ? "0" : "");
        auto* c = find(*editor,id);
        check(c && !c->getBounds().isEmpty(), "Missing or empty UI for " + id);
    }
    editor->setSize(798,510);
    if (screenshots) snapshot(*editor,"small.png");
    std::cout << "Editor, six pages and " << numKeys << " parameter bindings passed" << std::endl;
}
}

int main(int argc, char** argv)
try
{
    juce::ScopedJuceInitialiser_GUI gui;
    sakura::Processor processor;
    audioTests(processor);
    editorTests(processor,argc > 1 && juce::String(argv[1]) == "--screenshots");
    processor.releaseResources();
    return 0;
}
catch (const std::exception& ex)
{
    std::cerr << ex.what() << std::endl;
    return 1;
}
