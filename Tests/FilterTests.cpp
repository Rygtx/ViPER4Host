#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>
#include <viper/effects/DynamicEQ.h>
#include <viper/effects/IIRFilter.h>
#include <viper/effects/LUFSTargeting.h>
#include <viper/effects/ViPERDDC.h>

enum class Filter { graphic, dynamic, ddc, loudness };

// This translation unit is built twice. Only the reference target renames
// the four DSP classes, leaving their public API and the input identical.
#ifdef VIPER4HOST_REFERENCE
namespace reference
#else
namespace optimized
#endif
{
std::vector<float> render(Filter filter, int rate)
{
    IIRFilter eq(10);
    DynamicEQ dynamic;
    ViPERDDC ddc;
    LUFSTargeting loudness;
    eq.SetSamplingRate(rate);
    dynamic.SetSamplingRate(rate);
    ddc.SetSamplingRate(rate);
    loudness.SetSamplingRate(rate);
    eq.SetEnable(true);
    dynamic.SetEnable(true);
    dynamic.SetBandCount(10);
    loudness.SetEnable(true);

    // Run past the last LUFS history slot, including the first complete
    // 400 ms window, silence, and live target/speed changes between steps.
    const int span = filter == Filter::loudness ? rate + 37 : 4099;
    std::vector<float> audio(2*span*6);
    std::minstd_rand rng(159);
    for (int part=0; part<6; ++part)
    {
        if (filter == Filter::graphic)
        {
            constexpr int banks[] {10,15,25,31,31,10};
            eq.SetBandCount(banks[part]);
            for (int k=0; k<banks[part]; ++k)
                eq.SetBandLevel(k,float((k*7+part)%21-10));
        }
        if (filter == Filter::dynamic)
            for (int k=0; k<10; ++k)
            {
                dynamic.SetBandFrequency(k,float(32 << k));
                dynamic.SetBandQ(k,0.7f+0.2f*k);
                dynamic.SetBandFilterType(k,k%3);
                dynamic.SetBandThreshold(k,float(-8*k));
                dynamic.SetBandGain(k,part%3 == 0 ? 0.0f : k%2 ? 4.0f : -3.0f);
                dynamic.SetBandAttack(k,1.0f+k);
                dynamic.SetBandRelease(k,30.0f+10*k);
            }
        if (filter == Filter::ddc && part%2 == 0)
        {
            std::vector<float> low, high;
            const int stages = part == 0 ? 1 : part == 2 ? 17 : 128;
            for (int k=0; k<stages; ++k)
            {
                const float shift = (k%9-4)*0.003f;
                low.insert(low.end(),{0.999f,0.01f+shift,0.002f,-0.013f,0.001f});
                high.insert(high.end(),{0.998f,-0.03f,0.01f,0.018f+shift,0.003f});
            }
            ddc.SetCoeffs((uint32_t)low.size(),low.data(),high.data());
            ddc.SetEnable(true);
            ddc.Reset();
        }
        loudness.SetSpeed(part%3);
        loudness.SetTargetLUFS(-12.0f-2*part);
        loudness.SetMaxGain(part%2 ? 8.0f : 5.0f);
        constexpr int blocks[] {1,7,64,255,3,128,511,37};
        for (int pos=0, block=0; pos<span; ++block)
        {
            const int n = std::min(span-pos,blocks[block%std::size(blocks)]);
            auto* samples = audio.data()+2*(part*span+pos);
            for (int i=0; i<2*n; ++i)
            {
                const float scale = part == 3 ? 0.0f : (pos+i/2)%997 < 200 ? 0.3f : 0.035f;
                samples[i] = scale*(float(rng())/rng.max()-0.5f);
            }
            switch (filter)
            {
                case Filter::graphic: eq.Process(samples,n); break;
                case Filter::dynamic: dynamic.Process(samples,n); break;
                case Filter::ddc: ddc.Process(samples,n); break;
                case Filter::loudness: loudness.Process(samples,n); break;
            }
            pos += n;
        }
    }
    return audio;
}
}

#ifndef VIPER4HOST_REFERENCE
namespace reference { std::vector<float> render(Filter,int); }

int main()
{
    for (const auto filter : {Filter::graphic, Filter::dynamic, Filter::ddc, Filter::loudness})
    {
        constexpr const char* names[] {"Graphic EQ","Dynamic EQ","DDC","LUFS"};
        const auto* name = names[(int)filter];
        float error = 0;
        for (int rate : {44100,48000,96000,192000})
        {
            if (filter == Filter::ddc && rate>48000) continue;
            const auto expected = reference::render(filter,rate);
            const auto actual = optimized::render(filter,rate);
            for (size_t i=0; i<expected.size(); ++i)
            {
                const float delta = std::abs(expected[i]-actual[i]);
                if (!std::isfinite(delta) || delta>1.0e-6f)
                {
                    std::cerr << name << " at " << rate << " Hz, sample " << i
                              << " expected " << expected[i] << ", got " << actual[i] << std::endl;
                    return 1;
                }
                error = std::max(error,delta);
            }
        }
        std::cout << name << " vs reference, max error " << error << std::endl;
    }
}
#endif
