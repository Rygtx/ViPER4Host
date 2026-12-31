#include <type_traits>
#include <viper/effects/IIRFilter.h>
#include <viper/effects/ViPERDDC.h>
#include <viper/effects/AnalogX.h>

void AnalogX::Process(float* samples, uint32_t size)
{
    if (!enable_) return;
    // Keep the input audible while Harmonic primes its history. Fade in the
    // filtered signal per frame instead of muting entire blocks for 250 ms.
    const auto ramp = std::max(1u, sampling_rate_ * 15 / 1000);
    for (uint32_t i = 0; i < size; ++i)
    {
        if (freq_range_ < ramp) ++freq_range_;
        const float mix = float(freq_range_) / ramp;
        for (int c = 0; c < 2; ++c)
        {
            auto& sample = samples[2*i+c];
            const double harmonic = harmonic_[c].Process(high_pass_[c].ProcessSample(sample));
            const double low = low_pass_[c].ProcessSample(sample + harmonic * gain_);
            const float wet = float(peak_[c].ProcessSample(low * 0.8));
            sample = mix == 1 ? wet : sample + mix * (wet - sample);
        }
    }
}

void IIRFilter::Process(float* samples, uint32_t size)
{
    if (!enable_ || !size) return;
    const auto* coeffs = min_phase_iir_coeffs_.GetCoefficients();
    if (!coeffs) return;

    // The bands are parallel. They share x[n-1] and x[n-2], and only need
    // their own stereo y[n-1] and y[n-2]. Reset() clears the entire buffer.
    constexpr auto maxBands = std::tuple_size_v<decltype(band_levels_with_q_)>;
    static_assert(4 + 4*maxBands <= std::extent_v<decltype(buf_)>);
    double l1 = buf_[0], r1 = buf_[1], l2 = buf_[2], r2 = buf_[3];
    for (uint32_t i=0; i<size; ++i)
    {
        const double left = samples[2*i], right = samples[2*i+1];
        const double dl = left-l2, dr = right-r2;
        l2 = l1; r2 = r1;
        l1 = left; r1 = right;
        double sumL = 0, sumR = 0;
        for (uint32_t k=0; k<bands_; ++k)
        {
            const auto* c = coeffs + 4*k;
            auto* y = buf_ + 4 + 4*k;
            const double l = c[2]*y[0] + c[1]*dl - c[0]*y[2];
            const double r = c[2]*y[1] + c[1]*dr - c[0]*y[3];
            y[2] = y[0]; y[3] = y[1];
            y[0] = l; y[1] = r;
            sumL += l*band_levels_with_q_[k];
            sumR += r*band_levels_with_q_[k];
        }
        samples[2*i] = static_cast<float>(sumL);
        samples[2*i+1] = static_cast<float>(sumR);
    }
    buf_[0] = l1; buf_[1] = r1;
    buf_[2] = l2; buf_[3] = r2;
}

void ViPERDDC::Process(float* samples, uint32_t size)
{
    if (!enable_ || !set_coeffs_ok_ || !size) return;
    if (sampling_rate_ != 44100 && sampling_rate_ != 48000) return;
    const auto& coeffs = sampling_rate_ == 44100 ? coeffs_arr44100_ : coeffs_arr48000_;

    // Run one cascade stage over the block before moving to the next.
    // All eight delay elements stay local for the duration of that stage.
    for (uint32_t k=0; k<arr_size_; ++k)
    {
        const auto [b0,b1,b2,a1,a2] = coeffs[k];
        float xl1 = x1_l_[k], xr1 = x1_r_[k], xl2 = x2_l_[k], xr2 = x2_r_[k];
        float yl1 = y1_l_[k], yr1 = y1_r_[k], yl2 = y2_l_[k], yr2 = y2_r_[k];
        for (uint32_t i=0; i<size; ++i)
        {
            const float l = samples[2*i], r = samples[2*i+1];
            const float left = l*b0 + xl1*b1 + xl2*b2 + yl1*a1 + yl2*a2;
            const float right = r*b0 + xr1*b1 + xr2*b2 + yr1*a1 + yr2*a2;
            xl2 = xl1; xr2 = xr1;
            xl1 = l; xr1 = r;
            yl2 = yl1; yr2 = yr1;
            yl1 = left; yr1 = right;
            samples[2*i] = left;
            samples[2*i+1] = right;
        }
        x1_l_[k] = xl1; x1_r_[k] = xr1;
        x2_l_[k] = xl2; x2_r_[k] = xr2;
        y1_l_[k] = yl1; y1_r_[k] = yr1;
        y2_l_[k] = yl2; y2_r_[k] = yr2;
    }
}
