#pragma once
#include <algorithm>
#include <memory>
#include <vector>
#include <viper/utils/PConvSingle.h>
#include <viper/utils/pffft.h>

namespace viperhost
{
// One channel. The first 4096 taps use ViPER's zero-latency convolution.
// The remaining taps can wait two hops: one to collect input and one to
// spread the spectral products over the following audio callbacks.
class ImpulseResponse
{
    static constexpr int hop = 2048, fftSize = 2*hop;

    struct Tail
    {
        struct alignas(16) Spectrum { float data[fftSize]; };
        std::unique_ptr<PFFFT_Setup,decltype(&pffft_destroy_setup)> fft {
            pffft_new_setup(fftSize,PFFFT_REAL),pffft_destroy_setup };
        std::vector<Spectrum> filters, history;
        Spectrum input {}, output {}, sum {}, work;
        int position = 0, newest = 0, valid = 0;

        bool prepare(const float* taps, int length)
        {
            if (!fft) return false;
            filters.resize((length+hop-1)/hop);
            history.resize(filters.size());
            for (auto& filter : filters)
            {
                const int n = std::min(length,hop);
                std::copy_n(taps,n,input.data);
                std::fill(input.data+n,input.data+fftSize,0.0f);
                pffft_transform(fft.get(),input.data,filter.data,work.data,PFFFT_FORWARD);
                taps += n;
                length -= n;
            }
            reset();
            return true;
        }

        void reset() noexcept
        {
            // Invalidate old spectra without clearing several MiB on the audio thread.
            position = newest = valid = 0;
            input = {};
            output = {};
            sum = {};
        }

        void advance(int n) noexcept
        {
            // Only complete blocks enter history. Map both endpoints to the
            // same partition grid so changing block size cannot skip a product.
            const int count = (int)filters.size();
            const int end = (position+n)*valid/hop;
            for (int k=position*valid/hop; k<end; ++k)
            {
                const int slot = (newest+k)%count;
                pffft_zconvolve_accumulate(fft.get(),history[slot].data,filters[k].data,
                                          sum.data,1.0f/fftSize);
            }
            position += n;
            if (position<hop) return;

            // Overlap-save: discard the first half of the inverse transform.
            pffft_transform(fft.get(),sum.data,output.data,work.data,PFFFT_BACKWARD);
            sum = {};
            newest = (newest+count-1)%count;
            pffft_transform(fft.get(),input.data,history[newest].data,work.data,PFFFT_FORWARD);
            std::copy_n(input.data+hop,hop,input.data);
            valid = std::min(valid+1,count);
            position = 0;
        }
    };

public:
    bool prepare(const float* taps, int length)
    {
        tail.reset();
        if (!head.LoadKernel(taps,std::min(length,fftSize),128)) return false;
        if (length<=fftSize) return true;
        tail = std::make_unique<Tail>();
        return tail->prepare(taps+fftSize,length-fftSize);
    }

    void reset() noexcept
    {
        head.Reset();
        if (tail) tail->reset();
    }

    void process(float* audio, int channel, int frames) noexcept
    {
        if (!tail)
        {
            head.ConvolveInterleaved(audio,channel,frames);
            return;
        }
        while (frames>0)
        {
            const int n = std::min(frames,hop-tail->position);
            const int start = hop+tail->position;
            for (int i=0; i<n; ++i) tail->input.data[start+i] = audio[2*i+channel];
            head.ConvolveInterleaved(audio,channel,n);
            for (int i=0; i<n; ++i) audio[2*i+channel] += tail->output.data[start+i];
            tail->advance(n);
            audio += 2*n;
            frames -= n;
        }
    }

private:
    PConvSingle head;
    std::unique_ptr<Tail> tail;
};
}
