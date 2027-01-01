#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
#include <stdexcept>

static void check(bool ok, const juce::String& message)
{
    if (!ok) throw std::runtime_error(message.toStdString());
}

int main(int argc, char** argv)
try
{
    juce::ScopedJuceInitialiser_GUI gui;
    check(argc == 3 || argc == 5, "usage: ViPER4HostTestHost <VST|VST3> <file> [--save-state|--check-state <fixture>]");
    juce::AudioPluginFormatManager manager;
    juce::addDefaultFormatsToManager(manager);
    juce::OwnedArray<juce::PluginDescription> plugins;
    for (auto* format : manager.getFormats())
        if (format->getName() == argv[1])
            format->findAllTypesForFile(plugins, juce::String::fromUTF8(argv[2]));

    check(plugins.size() == 1, "Scan failed for " + juce::String::fromUTF8(argv[2]));
    juce::String error;
    auto instance = manager.createPluginInstance(*plugins[0], 48000.0, 512, error);
    check(instance != nullptr, "Create failed " + error);
    auto& fx = *instance;
    fx.prepareToPlay(48000.0, 512);
    check(fx.getName()=="ViPER4Host","Unexpected plug-in name " + fx.getName());
    std::cout << fx.getName() << ", " << fx.getParameters().size() << " parameters, "
              << fx.getLatencySamples() << " samples latency" << std::endl;
    check(fx.getLatencySamples() == 256, "Unexpected latency");
    // VST3 may present parameters in a different order. Match switches by host name.
    constexpr const char* switches[] {
        #define SWITCH(k,n,...) n,
        #define KNOB(...) nullptr,
        #define CHOICE(...) nullptr,
        #include "../Source/ParameterList.inc"
        #undef SWITCH
        #undef KNOB
        #undef CHOICE
    };
    constexpr int parameterCount = (int)std::size(switches);
    check(fx.getParameters().size() == parameterCount,"Unexpected parameter count");
    for (auto* name : switches)
    {
        if (!name) continue;
        juce::AudioProcessorParameter* p = nullptr;
        for (auto* candidate : fx.getParameters())
            if (candidate->getName(64)==name) { p=candidate; break; }
        check(p && p->getValue()==0,
              "Missing or enabled initial switch " + juce::String(name));
    }
    // VST2 does not expose reliable parameter defaults. Capture a fresh instance.
    std::vector<float> initial;
    for (auto* p : fx.getParameters()) initial.push_back(p->getValue());
    check(fx.getTotalNumInputChannels() == 2 && fx.getTotalNumOutputChannels() == 2, "Bus mismatch");
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    buf.clear();
    buf.setSample(0, 0, 0.125f);
    fx.processBlock(buf, midi);
    check(std::abs(buf.getSample(0, 256) - 0.125f) < 1.0e-5f, "Impulse mismatch");
    check(buf.getMagnitude(1, 0, 512) < 1.0e-6f, "Crosstalk");
    juce::AudioProcessorParameter *bass = nullptr, *order = nullptr;
    for (auto* p : fx.getParameters())
    {
        if (p->getName(64) == "ViPER Bass") bass = p;
        if (p->getName(64) == "Harmonic Order") order = p;
    }
    check(bass != nullptr, "Bass switch missing");
    check(order != nullptr,"Harmonic order missing");
    if (juce::String(argv[1]) == "VST3")
    {
        for (auto* p : fx.getParameters())
            check(std::abs(p->getDefaultValue()-p->getValue())<1.0e-5f,
                  "Initial value differs from VST3 default " + p->getName(64));
        check(order->isDiscrete() && order->getNumSteps()==4,"Host did not receive four harmonic orders");
        for (int i=0; i<4; ++i)
            check(order->getText(i/3.0f,16) == juce::String(i+2),"Wrong harmonic order text");
    }
    juce::MemoryBlock state;
    fx.getStateInformation(state);
    check(state.getSize() > 0, "No state");
    // Exercise real wrapper automation and the transition back to a saved
    // mix. The dry input is constant, so any jump in the wet gain is visible.
    for (auto* p : fx.getParameters())
        if (p->getName(64)=="Channel Balance" || p->getName(64)=="Balance")
            p->setValueNotifyingHost(1.0f);
    for (const bool restore : {false,true})
    {
        if (restore) fx.setStateInformation(state.getData(),(int)state.getSize());
        for (int block=0; block<2; ++block)
        {
            for (int ch=0; ch<2; ++ch)
                std::fill_n(buf.getWritePointer(ch),512,0.125f);
            fx.processBlock(buf,midi);
            for (int j=0; j<512; ++j)
            {
                const int t = block*512+j-fx.getLatencySamples();
                if (t<0) continue;
                const float amount = std::min(1.0f,(t+1)/720.0f);
                const float left = 0.125f*(restore ? amount : 1.0f-amount);
                check(std::abs(buf.getSample(0,j)-left)<5.0e-6f
                      && buf.getSample(1,j)==0.125f,"Unexpected balance automation or recall ramp");
            }
        }
    }
    bass->setValueNotifyingHost(1.0f);
    for (int i = 0; i < 14; ++i)
    {
        buf.clear();
        for (int j = 0; j < 512; ++j)
            buf.setSample(0, j, 0.1f * std::sin((i*512 + j) * juce::MathConstants<float>::twoPi / 1200));
        fx.processBlock(buf, midi);
    }
    check(buf.getMagnitude(0, 0, 512) > 0.12f, "Bass parameter did not change audio");
    for (int i=0; i<parameterCount; ++i)
        fx.getParameters()[i]->setValueNotifyingHost(initial[i] > 0.5f ? 0.0f : 1.0f);
    fx.setStateInformation(state.getData(), (int) state.getSize());
    for (int i=0; i<parameterCount; ++i)
    {
        auto* p = fx.getParameters()[i];
        check(std::abs(initial[i]-p->getValue()) < 1.0e-5f, "State restore failed for " + p->getName(64));
    }
    check(fx.hasEditor(), "No editor");
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(fx.createEditorIfNeeded());
        check(editor && editor->getWidth() > 500, "Cannot open editor");
    }
    // Cross-build compatibility: run these modes in separate processes so the
    // host cannot reuse a module already loaded under the same plugin ID.
    if (argc==5)
    {
        const auto path = juce::File::getCurrentWorkingDirectory().getChildFile(juce::String::fromUTF8(argv[4]));
        const auto mode = juce::String(argv[3]);
        const bool save = mode=="--save-state";
        check(save || mode=="--check-state","Unknown fixture mode");
        auto xml = save ? std::make_unique<juce::XmlElement>("HostState") : juce::parseXML(path);
        check(xml && xml->hasTagName("HostState"),"Missing state fixture");
        if (save)
        {
            check(!path.exists(),"Use a new fixture path");
            for (int i=0;i<parameterCount;++i)
                fx.getParameters()[i]->setValueNotifyingHost(float((37*i+9)%101)/100);
            fx.getStateInformation(state);
            xml->setAttribute("state",state.toBase64Encoding());
        }
        else
        {
            check(xml->getNumChildElements()==parameterCount &&
                  state.fromBase64Encoding(xml->getStringAttribute("state")),"Invalid fixture");
        }
        // Do not read the source wrapper's cached automation input (e.g. 0.09
        // for a switch). Both builds must decode the chunk into a fresh instance.
        auto recalled = manager.createPluginInstance(*plugins[0],48000.0,512,error);
        check(recalled!=nullptr,"Cannot create recall instance "+error);
        recalled->prepareToPlay(48000.0,512);
        recalled->setStateInformation(state.getData(),(int)state.getSize());
        int changed = 0;
        for (int i=0;i<parameterCount;++i)
        {
            auto& p = *recalled->getParameters()[i];
            if (std::abs(initial[i]-p.getValue())>1.0e-5f) ++changed;
            auto* node = save ? xml->createNewChildElement("Parameter") : xml->getChildElement(i);
            if (save)
            {
                node->setAttribute("name",p.getName(64));
                node->setAttribute("default",initial[i]);
                node->setAttribute("value",p.getValue());
            }
            else check(node->getStringAttribute("name")==p.getName(64)
                    && std::abs(node->getDoubleAttribute("default",-1)-initial[i])<1.0e-5
                    && std::abs(node->getDoubleAttribute("value",-1)-p.getValue())<1.0e-5,
                    "Incompatible state at index "+juce::String(i)+" / "+p.getName(64));
        }
        recalled->releaseResources();
        check(changed>parameterCount/2,"Fixture did not restore a non-default sound");
        if (save) check(xml->writeTo(path),"Fixture write failed");
        std::cout<<(save ? "Saved" : "Verified")<<" state for "<<parameterCount<<" parameters"<<std::endl;
    }
    fx.releaseResources();
    std::cout << "Scan, processing, automation, state and editor passed" << std::endl;
    return 0;
}
catch (const std::exception& ex)
{
    std::cerr << ex.what() << std::endl;
    return 1;
}
