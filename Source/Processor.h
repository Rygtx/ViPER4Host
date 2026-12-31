#pragma once
#include "Parameters.h"
#include "Correction.h"
#include "SpectrumTap.h"
#include <viper/effects/SoftwareLimiter.h>

class ViPER;

namespace viperhost
{
class Processor final : public juce::AudioProcessor, private State::Listener
{
public:
    Processor();
    ~Processor() override;
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return JucePlugin_Name; }
    void changeProgramName(int, const juce::String&) override {}

    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void prepareToPlay(double, int) override;
    void releaseResources() override;
    void reset() override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    Values readValues() const noexcept;
    static constexpr int latency = 256;
    State state { *this, nullptr, "ViPER4Host", makeLayout() };
    std::array<std::atomic<float>, 2> peaks {};
    SpectrumTap spectrum;
    Correction correction;
    std::atomic<int> language { 0 }; // Editor preference, outside the automation parameter list.
    std::atomic<int> currentRate { 0 };
    // Momentary editor audition. Never serialised or exposed to automation.
    std::atomic<bool> auditionDry { false };
    static bool supportsRate(int rate) { return rate >= 44100 && rate <= 192000; }

private:
    static constexpr int block = 256;
    void render(juce::AudioBuffer<float>&, bool);
    void updateOutput(bool snap);
    void configure(const Values&);
    void parameterChanged(const juce::String&, float) override;
    std::array<std::atomic<float>*, numKeys> raw {};
    std::atomic<unsigned> parameterRevision { 0 };
    unsigned appliedRevision = 0;
    Values activeValues {};
    std::unique_ptr<ViPER> engine;
    std::vector<float> frames;
    std::array<std::array<float, latency>, 2> dry {};
    int writeIndex = 0;
    juce::SmoothedValue<float> wetMix, leftTrim, rightTrim;
    void updateMix(bool reset) noexcept;
    bool auditioning = false;
    std::array<SoftwareLimiter, 2> limiters;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
}
