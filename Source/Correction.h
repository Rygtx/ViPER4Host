#pragma once
#include "Parameters.h"

namespace viperhost
{
// Models retain source data for project recall. UI/host threads prepare
// kernels, and the audio thread only exchanges pointers at block boundaries.
class Correction
{
public:
    Correction();
    ~Correction();
    static bool supportsProfile(int rate) { return rate==44100 || rate==48000; }
    struct Info
    {
        juce::String name;
        int rate = 0;
        juce::uint64 signature = 0;
    };
    bool load(Key, const juce::File&);
    void clear(Key);
    Info info(Key) const;
    void save(juce::XmlElement&) const;
    bool restore(const juce::XmlElement&);
    void prepare(int);
    void reset();
    void process(float*, int, const Values&);
    std::atomic<unsigned> revision {0};

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}
