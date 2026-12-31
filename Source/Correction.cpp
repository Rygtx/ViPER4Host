#include "Correction.h"
#include "ImpulseResponse.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <viper/effects/VHE.h>
#include <viper/effects/ViPERDDC.h>
#include <charconv>

namespace viperhost
{
namespace
{
using namespace juce;
constexpr int maxImpulseBytes = 4*1024*1024, maxProfileBytes = 64*1024;
int limit(Key key) { return key == irOn ? maxImpulseBytes : maxProfileBytes; }

struct Impulse
{
    bool decode(const MemoryBlock& block)
    {
        WavAudioFormat format;
        std::unique_ptr<AudioFormatReader> reader(format.createReaderFor(new MemoryInputStream(block,false),true));
        if (!reader || (reader->numChannels!=1 && reader->numChannels!=2)
            || reader->lengthInSamples<16 || reader->lengthInSamples>262144
            || reader->sampleRate<44100 || reader->sampleRate>192000) return false;
        const int size = (int)reader->lengthInSamples;
        rate = roundToInt(reader->sampleRate);
        AudioBuffer<float> data((int)reader->numChannels,size);
        if (!reader->read(&data,0,size,0,true,true)) return false;
        bool nonZero = false;
        for (int ch=0; ch<data.getNumChannels(); ++ch)
            for (int i=0; i<size; ++i)
            {
                const float x = data.getSample(ch,i);
                if (!std::isfinite(x) || std::abs(x)>100) return false;
                nonZero |= x!=0;
            }
        return nonZero && left.prepare(data.getReadPointer(0),size)
                       && right.prepare(data.getReadPointer(data.getNumChannels()-1),size);
    }

    void process(float* audio, int n, bool enable, float cross)
    {
        if (!enable)
        {
            active = false;
            return;
        }
        if (!active)
        {
            left.reset();
            right.reset();
            active = true;
        }
        left.process(audio,0,n);
        right.process(audio,1,n);
        if (cross>0)
            for (int i=0; i<2*n; i+=2)
            {
                const float l = audio[i], r = audio[i+1];
                audio[i] = l + cross*(r-l);
                audio[i+1] = r + cross*(l-r);
            }
    }

    ImpulseResponse left, right;
    bool active = false;
    int rate = 0;
};

struct Profile
{
    bool decode(const MemoryBlock& data)
    {
        std::vector<float> low, high;
        for (auto line : StringArray::fromLines(String::createStringFromData(data.getData(),(int)data.getSize())))
        {
            line = line.trim();
            if (line.isEmpty() || line.startsWithChar('#')) continue;
            const auto prefix = line.upToFirstOccurrenceOf(":",false,false).trim().toUpperCase();
            if (prefix!="SR_44100" && prefix!="SR_48000") return false;
            auto& row = prefix=="SR_44100" ? low : high;
            if (!row.empty()) return false;
            for (auto item : StringArray::fromTokens(line.fromFirstOccurrenceOf(":",false,false),",",""))
            {
                auto token = item.trim().toStdString();
                if (token.empty() || row.size()>=5*128) return false;
                float x = 0;
                auto* end = token.data()+token.size();
                const auto result = std::from_chars(token.data()+(token.front()=='+'),end,x);
                if (result.ec!=std::errc() || result.ptr!=end || !std::isfinite(x) || std::abs(x)>100) return false;
                row.push_back(x);
                if (row.size()%5==0)
                {
                    // ViPER adds the two feedback terms. Check both poles are inside the unit circle.
                    const double a1 = row[row.size()-2], a2 = x;
                    if (std::abs(a2)>=1 || std::abs(a1)>=1-a2) return false;
                }
            }
        }
        if (low.empty() || low.size()!=high.size() || low.size()%5!=0) return false;
        effect.SetCoeffs((uint32_t)low.size(),low.data(),high.data());
        return true;
    }
    ViPERDDC effect;
    int rate = 0;
};

template<class T>
struct Slot
{
    bool replace(String name, MemoryBlock data)
    {
        std::unique_ptr<T> next;
        if (data.getSize())
        {
            next = std::make_unique<T>();
            if (!next->decode(data)) return false;
        }
        auto rate = next ? next->rate : 0;
        {
            const SpinLock::ScopedLockType lock(exchange);
            pending.swap(next);
            dirty.store(true,std::memory_order_release);
        }
        metadata = {name,rate};
        bytes = std::move(data);
        return true;
    }
    T* acquire()
    {
        if (!dirty.load(std::memory_order_acquire)) return active.get();
        const SpinLock::ScopedTryLockType lock(exchange);
        if (lock.isLocked())
        {
            active.swap(pending);
            dirty.store(false,std::memory_order_relaxed);
        }
        return active.get();
    }
    SpinLock exchange;
    std::atomic<bool> dirty {false};
    std::unique_ptr<T> active,pending;
    Correction::Info metadata;
    MemoryBlock bytes;
};
}

struct Correction::Impl
{
    CriticalSection modelLock;
    Slot<Impulse> ir;
    Slot<Profile> ddc;
    std::array<std::unique_ptr<VHE>,5> surround;
    int hz = 0, level = -1;

    bool replace(Key key,const String& name,MemoryBlock data)
    {
        const ScopedLock lock(modelLock);
        return key==irOn ? ir.replace(name,std::move(data)) : ddc.replace(name,std::move(data));
    }
};

Correction::Correction() : impl(std::make_unique<Impl>()) {}
Correction::~Correction() = default;

bool Correction::load(Key key,const File& file)
{
    MemoryBlock data;
    if (!file.existsAsFile() || file.getSize()<=0 || file.getSize()>limit(key)
        || !file.loadFileAsData(data) || !data.getSize() || data.getSize()>(size_t)limit(key)
        || !impl->replace(key,file.getFileName(),std::move(data))) return false;
    ++revision;
    return true;
}

void Correction::clear(Key key)
{
    impl->replace(key,{},{});
    ++revision;
}

Correction::Info Correction::info(Key key) const
{
    const ScopedLock lock(impl->modelLock);
    return key==irOn ? impl->ir.metadata : impl->ddc.metadata;
}

void Correction::save(XmlElement& xml) const
{
    const ScopedLock lock(impl->modelLock);
    for (Key k : {irOn,ddcOn})
    {
        const auto& bytes = k==irOn ? impl->ir.bytes : impl->ddc.bytes;
        if (!bytes.getSize()) continue;
        const String id = defs[k].id;
        xml.setAttribute(id+"Data",Base64::toBase64(bytes.getData(),bytes.getSize()));
        xml.setAttribute(id+"File",info(k).name);
    }
}

void Correction::restore(const XmlElement& xml)
{
    for (Key k : {irOn,ddcOn})
    {
        const String id = defs[k].id;
        const auto data = xml.getStringAttribute(id+"Data");
        MemoryOutputStream out;
        if (data.isEmpty() || data.length()>limit(k)*4/3+4 || !Base64::convertFromBase64(out,data)
            || !out.getDataSize() || out.getDataSize()>(size_t)limit(k)
            || !impl->replace(k,xml.getStringAttribute(id+"File"),out.getMemoryBlock()))
            impl->replace(k,{},{});
    }
    ++revision;
}

void Correction::prepare(int hz)
{
    impl->hz = hz;
    impl->level = -1;
    for (int i=0; i<5; ++i)
    {
        auto& fx = impl->surround[i];
        fx.reset();
        if (!supportsProfile(hz)) continue;
        fx = std::make_unique<VHE>();
        fx->SetSamplingRate(hz);
        fx->SetEffectLevel(i);
        fx->SetEnable(true); // Load this bank once, outside the audio callback.
        fx->SetEnable(false);
    }
    reset();
}

void Correction::reset()
{
    if (auto* ir = impl->ir.acquire()) ir->active = false;
    if (auto* ddc = impl->ddc.acquire()) ddc->effect.Reset();
    if (impl->level>=0) impl->surround[impl->level]->SetEnable(false);
    impl->level = -1;
}

void Correction::process(float* audio,int n,const Values& v)
{
    if (auto* ir = impl->ir.acquire())
        ir->process(audio,n,v[irOn]!=0 && ir->rate==impl->hz,v[irCross]*0.01f);
    if (!supportsProfile(impl->hz)) return;
    const int next = v[vheOn]!=0 ? (int)v[vheLevel] : -1;
    if (next!=impl->level)
    {
        if (impl->level>=0) impl->surround[impl->level]->SetEnable(false);
        if (next>=0) impl->surround[next]->SetEnable(true);
        impl->level = next;
    }
    if (next>=0) impl->surround[next]->Process(audio,audio,n);
    if (auto* ddc = impl->ddc.acquire())
    {
        ddc->effect.SetSamplingRate(impl->hz);
        ddc->effect.SetEnable(v[ddcOn]!=0);
        ddc->effect.Process(audio,n);
    }
}
}
