#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace viperhost
{
// The host owns the final wet stage. Its lookahead also defines the dry delay
// and the latency reported to the host, at every supported sample rate.
class OutputLimiter
{
public:
    static constexpr int latency = 256;

    void prepare(double sampleRate) noexcept
    {
        release = 1.0f - std::exp(-1.0f / (0.080f * static_cast<float>(sampleRate)));
        reset();
    }
    void reset() noexcept
    {
        delay.fill(0);
        index = 0;
        envelope = minimum = 1;
    }
    void setCeiling(float linear) noexcept { ceiling = linear; }

    float process(float sample) noexcept
    {
        if (!std::isfinite(sample)) sample = 0;
        // The window includes the outgoing sample and excludes the incoming
        // one. Split it into the previous block's suffix and this one's prefix.
        if (index == 0)
        {
            prefix = 0;
            float peak = 0;
            for (int i = latency; i-- > 0;)
                suffix[i] = peak = std::max(peak, std::abs(delay[i]));
        }
        const float peak = std::max(prefix, suffix[index]);
        prefix = std::max(prefix, std::abs(sample));
        const float target = peak > ceiling ? ceiling / peak : 1.0f;
        envelope = std::min(target, envelope + release * (1.0f - envelope));
        minimum = std::min(minimum, envelope);
        const float delayed = std::exchange(delay[index], sample);
        index = (index + 1) % latency;
        return delayed * envelope;
    }

    // Audio thread only. Keep brief transients between editor timer ticks.
    float takeReduction() noexcept { return 1.0f - std::exchange(minimum, 1.0f); }

private:
    std::array<float,latency> delay {}, suffix {};
    int index = 0;
    float release = 0, ceiling = 1, envelope = 1, minimum = 1, prefix = 0;
};
}
