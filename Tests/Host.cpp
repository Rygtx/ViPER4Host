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
    check(argc == 3, "usage: SakuraHost <VST|VST3> <file>");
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
    std::cout << fx.getName() << ", " << fx.getParameters().size() << " parameters, "
              << fx.getLatencySamples() << " samples latency" << std::endl;
    check(fx.getLatencySamples() == 256, "Unexpected latency");
    check(fx.getTotalNumInputChannels() == 2 && fx.getTotalNumOutputChannels() == 2, "Bus mismatch");
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    buf.clear();
    buf.setSample(0, 0, 0.125f);
    fx.processBlock(buf, midi);
    check(std::abs(buf.getSample(0, 256) - 0.125f) < 1.0e-5f, "Impulse mismatch");
    check(buf.getMagnitude(1, 0, 512) < 1.0e-6f, "Crosstalk");
    juce::AudioProcessorParameter* bass = nullptr;
    for (auto* p : fx.getParameters())
        if (p->getName(64) == "ViPER Bass") bass = p;
    check(bass != nullptr, "Bass switch missing");
    juce::MemoryBlock state;
    fx.getStateInformation(state);
    check(state.getSize() > 0, "No state");
    bass->setValueNotifyingHost(1.0f);
    for (int i = 0; i < 14; ++i)
    {
        buf.clear();
        for (int j = 0; j < 512; ++j)
            buf.setSample(0, j, 0.1f * std::sin((i*512 + j) * juce::MathConstants<float>::twoPi / 1200));
        fx.processBlock(buf, midi);
    }
    check(buf.getMagnitude(0, 0, 512) > 0.12f, "Bass parameter did not change audio");
    fx.setStateInformation(state.getData(), (int) state.getSize());
    check(bass->getValue() < 0.5f, "State restore failed");
    check(fx.hasEditor(), "No editor");
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(fx.createEditorIfNeeded());
        check(editor && editor->getWidth() > 500, "Cannot open editor");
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
