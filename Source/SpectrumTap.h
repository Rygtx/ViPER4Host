#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

namespace viperhost
{
// One audio producer, one editor reader. Unread samples stay in the FIFO
// for overlapping FFT windows. Neither side waits for the other.
class SpectrumTap
{
public:
    static constexpr int maxWindow = 32768;

    void reset() noexcept { discardBefore.store(written); }

    void push(const juce::AudioBuffer<float>& output) noexcept
    {
        if (!enabled.load(std::memory_order_relaxed)) return;
        const int n = juce::jmin(maxWindow,output.getNumSamples());
        if (fifo.getFreeSpace() < n)
        {
            // A stalled editor must not splice audio across the gap.
            reset();
            return;
        }

        const auto region = fifo.write(n);
        for (int ch=0; ch<2; ++ch)
        {
            const auto* src = output.getReadPointer(juce::jmin(ch,output.getNumChannels()-1),
                                                    output.getNumSamples()-n);
            buffer.copyFrom(ch,region.startIndex1,src,region.blockSize1);
            buffer.copyFrom(ch,region.startIndex2,src+region.blockSize1,region.blockSize2);
        }
        written += n;
    }

    // Editor thread only. Keep the storage alive even during editor teardown.
    void setEnabled(bool on) noexcept
    {
        if (on)
        {
            skip(fifo.getNumReady());
            retained = 0;
        }
        enabled.store(on);
    }

    void discardWindow() noexcept
    {
        skip(retained);
        retained = 0;
    }

    bool readLatest(juce::AudioBuffer<float>& window, bool& cleared) noexcept
    {
        const auto boundary = discardBefore.load();
        cleared = boundary > consumed;
        if (cleared)
        {
            skip(int(boundary-consumed));
            retained = 0;
        }

        const int available = fifo.getNumReady();
        if (available == retained) return false;
        const int size = window.getNumSamples();
        retained = juce::jmin(size,available);
        if (available>retained) skip(available-retained);
        int start1, n1, start2, n2;
        fifo.prepareToRead(retained,start1,n1,start2,n2);
        for (int ch=0; ch<2; ++ch)
        {
            window.clear(ch,0,size-retained);
            // Read only the published regions, never the writer's isClear flag.
            window.copyFrom(ch,size-retained,buffer.getReadPointer(ch,start1),n1);
            window.copyFrom(ch,size-retained+n1,buffer.getReadPointer(ch,start2),n2);
        }
        return true;
    }

private:
    void skip(int count) noexcept
    {
        fifo.finishedRead(count);
        consumed += count;
    }

    static constexpr int capacity = 2*maxWindow+1;
    juce::AbstractFifo fifo { capacity };
    juce::AudioBuffer<float> buffer { 2, capacity };
    std::atomic<bool> enabled { false };
    std::atomic<uint64_t> discardBefore { 0 };
    uint64_t written = 0, consumed = 0;
    int retained = 0;
};
}
