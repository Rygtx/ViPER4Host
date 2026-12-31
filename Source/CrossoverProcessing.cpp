#include <viper/effects/MultibandCompressor.h>
#include <viper/effects/StereoImager.h>
#include <cmath>
#include <numbers>

void MultibandCompressor::ConfigureCrossovers()
{
    // A fourth-order Linkwitz-Riley pair sums to a second-order all-pass.
    // Use the two former high-pass sections for two independent copies of
    // that all-pass, one on the input and one on the already mixed bands.
    for (uint32_t i = 0; i + 1 < band_count_; ++i)
    {
        const auto configure = [&](MultiBiquad& filter, MultiBiquad::FilterType type)
        {
            filter.RefreshFilter(type, 0, crossover_freqs_[i], sampling_rate_, 0.70710678f, false);
        };
        for (auto* f : {&lowpass_la_, &lowpass_lb_, &lowpass_ra_, &lowpass_rb_})
            configure((*f)[i], MultiBiquad::LOW_PASS);
        for (auto* f : {&highpass_la_, &highpass_lb_, &highpass_ra_, &highpass_rb_})
            configure((*f)[i], MultiBiquad::ALL_PASS);
    }
}

void MultibandCompressor::Process(float* samples, uint32_t size)
{
    if (!enable_) return;
    for (uint32_t frame = 0; frame < size; ++frame, samples += 2)
    {
        double l = samples[0], r = samples[1], sumL = 0, sumR = 0;
        for (uint32_t i = 0; i + 1 < band_count_; ++i)
        {
            const double lowL = lowpass_lb_[i].ProcessSample(lowpass_la_[i].ProcessSample(l));
            const double lowR = lowpass_rb_[i].ProcessSample(lowpass_ra_[i].ProcessSample(r));
            // Split the remaining highs, never the original full-range input.
            l = highpass_la_[i].ProcessSample(l) - lowL;
            r = highpass_ra_[i].ProcessSample(r) - lowR;
            float band[] {float(lowL), float(lowR)};
            compressors_[i].Process(band, 1);
            // Older bands must also see this split's phase shift before summing.
            if (i != 0)
            {
                sumL = highpass_lb_[i].ProcessSample(sumL);
                sumR = highpass_rb_[i].ProcessSample(sumR);
            }
            sumL += band[0];
            sumR += band[1];
        }
        float high[] {float(l), float(r)};
        compressors_[band_count_ - 1].Process(high, 1);
        samples[0] = float(sumL + high[0]);
        samples[1] = float(sumR + high[1]);
    }
}

void StereoImager::ConfigureCrossovers()
{
    // Reuse each band's buffer for its one-pole coefficient and integrator.
    // The constructor sizes these once. Retain history on crossover edits.
    for (uint32_t i = 0; i < kNumCrossovers; ++i)
    {
        const double g = std::tan(std::numbers::pi * crossover_freqs_[i] / sampling_rate_);
        band_buffers_[i].resize(2);
        band_buffers_[i][0] = float(g / (1 + g));
    }
}

void StereoImager::Reset()
{
    for (uint32_t i = 0; i < kNumCrossovers; ++i) band_buffers_[i][1] = 0;
}

void StereoImager::Process(float* samples, uint32_t size)
{
    if (!enable_) return;
    const auto lowPass = [](auto& filter, float side)
    {
        const float step = (side - filter[1]) * filter[0];
        const float out = filter[1] + step;
        filter[1] = out + step;
        return out;
    };
    // Complementary side bands L1, L2-L1, 1-L2. Apply only the difference
    // from unity, preserving the centre image and an exact 100% null.
    const auto& w = band_widths_;
    for (uint32_t frame = 0; frame < size; ++frame, samples += 2)
    {
        const float side = (samples[0] - samples[1]) * 0.5f;
        const float low = lowPass(band_buffers_[0], side);
        const float belowHigh = lowPass(band_buffers_[1], side);
        const float delta = (w[0]-w[1])*low + (w[1]-w[2])*belowHigh + (w[2]-1)*side;
        samples[0] += delta;
        samples[1] -= delta;
    }
}
