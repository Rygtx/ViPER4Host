#pragma once
#include "Parameters.h"
#include "Correction.h"
#include "SpectrumTap.h"
#include "OutputLimiter.h"

class ViPER;

namespace viperhost
{
// Compare file identity as well as time and size. JUCE replaces a preset via
// a temporary file, even when its new content has exactly the same length.
struct PresetVersion
{
    static PresetVersion read(const juce::File& file)
    {
        return {file.getFileIdentifier(),file.getLastModificationTime(),file.getSize()};
    }
    bool operator==(const PresetVersion&) const = default;
    juce::uint64 id = 0;
    juce::Time modified;
    juce::int64 size = 0;
};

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
    // File I/O and correction decoding run off the audio thread.
    bool savePreset(const juce::File&);
    bool loadPreset(const juce::File&);
    void restoreDefaults();
    // Editor A/B exchanges are deliberate parameter edits. No new host state.
    void swapTuning(Values& other);
    struct PresetStatus
    {
        juce::String name;
        bool modified = false;
    };
    PresetStatus presetStatus() const;
    void renameCurrentPreset(const juce::String& from, const juce::String& to);
    bool isSavedVersion(const juce::File&) const;

    Values readValues() const noexcept;
    static constexpr int latency = OutputLimiter::latency;
    State state { *this, nullptr, "ViPER4Host", makeLayout() };
    std::array<std::atomic<float>, 2> peaks {};
    std::array<std::atomic<float>, 2> reductions {};
    std::atomic<bool> hostBypassed { false };
    SpectrumTap spectrum;
    Correction correction;
    std::atomic<int> language { 0 }; // Editor preference, outside the automation parameter list.
    std::atomic<int> currentRate { 0 };
    // Momentary editor audition. Never serialised or exposed to automation.
    std::atomic<bool> auditionDry { false };
    std::atomic<bool> auditionMono { false };
    static bool supportsRate(int rate) { return rate >= 44100 && rate <= 192000; }

private:
    static constexpr int block = 256;
    std::unique_ptr<juce::XmlElement> audioStateXml();
    bool restoreAudioState(juce::XmlElement&, Values&);
    juce::uint64 soundSignature(const Values&) const;
    void rememberPreset(const juce::File&, const Values&);
    // Shared by successive editors. The audio callback never acquires this lock.
    juce::CriticalSection presetLock;
    juce::String presetName;
    juce::uint64 presetBaseline = 0, defaultBaseline = 0;
    struct SignatureCache
    {
        unsigned parameters, files;
        juce::uint64 signature;
    };
    mutable std::optional<SignatureCache> lastSignature;
    PresetVersion savedVersion;
    void render(juce::AudioBuffer<float>&, bool);
    void updateOutput(bool snap);
    void configure(const Values&);
    void parameterChanged(const juce::String&, float) override;
    std::array<std::atomic<float>*, numKeys> raw {};
    std::atomic<unsigned> parameterRevision { 0 };
    std::atomic<unsigned> tuningSequence { 0 };
    unsigned appliedRevision = 0;
    Values activeValues {};
    std::unique_ptr<ViPER> engine;
    std::vector<float> frames;
    std::array<std::array<float, latency>, 2> dry {};
    int writeIndex = 0;
    juce::SmoothedValue<float> wetMix, leftTrim, rightTrim, monoMix;
    void updateMix(bool reset) noexcept;
    bool auditioning = false;
    std::array<OutputLimiter, 2> limiters;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
}
