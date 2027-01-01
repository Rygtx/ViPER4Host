#pragma once
#include "SpectrumTap.h"
#include "Style.h"
#include <viper/utils/pffft.h>

namespace viperhost::ui
{
class Spectrum final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Spectrum(SpectrumTap& source) : tap(source)
    {
        setComponentID("outputSpectrum");
        setWantsKeyboardFocus(true);
        for (auto& channel : levels) channel.fill(floorDb);
        tap.setEnabled(true);
    }

    ~Spectrum() override { tap.setEnabled(false); }

    static constexpr int width = 192;
    static constexpr float floorDb = -80;
    static float frequency(float column) { return 20.0f*std::exp2(column*(std::log2(1000.0f)/width)); }
    static float columnFor(float hz) { return width*std::log2(hz/20.0f)/std::log2(1000.0f); }
    float levelAt(int ch, int column) const { return levels[ch][column]; }
    int selectedColumn() const { return cursor; }

    // Called from the editor timer. All windowing, FFT work and decay live here.
    void update(int sampleRate)
    {
        bool dirty = sampleRate != rate;
        if (dirty) configure(sampleRate);
        bool cleared = false;
        const bool fresh = tap.readLatest(samples,cleared);
        if (cleared || dirty)
        {
            for (auto& channel : levels) channel.fill(floorDb);
            dirty = true;
        }
        // Allow for a host block spanning multiple 40 ms timer intervals.
        if (fresh || cleared) idle = 0;
        else if (!dirty && idle<3)
        {
            // A transport pause may stop callbacks without resetting the processor.
            // Drop the overlap once so it cannot reappear when playback resumes.
            if (++idle<3) return;
            tap.discardWindow();
        }

        for (int ch=0; ch<2; ++ch)
        {
            const bool active = fresh && fft && samples.getMagnitude(ch,0,size) > 0;
            if (active) analyse(samples.getReadPointer(ch));
            for (int i=0; i<=width; ++i)
            {
                auto& last = levels[ch][i];
                const float db = active ? bandLevel(i) : floorDb;
                const float next = std::max(db,last-3.0f);
                dirty |= next != last;
                last = next;
            }
        }
        if (dirty) repaint();
    }

    void paint(juce::Graphics& g) override
    {
        using namespace style;
        label(g,tr(*this,"spectrum.title"),{3,0,151,30},17,white,true,Justification::centredLeft);
        label(g,pinned ? tr(*this,"spectrum.pinned") : "Hz  /  dBFS",{154,0,81,30},13,pinned ? channels[0] : monitorText,true,Justification::centredRight);
        g.setColour(Colour(0x5019142b));
        g.fillRoundedRectangle(0,37,238,164,12);
        if (hasKeyboardFocus(false))
        {
            g.setColour(channels[1]);
            g.drawRoundedRectangle(1,38,236,162,12,1.2f);
        }
        for (int db : {0,-20,-40,-60,-80})
        {
            const float y = yFor((float)db);
            label(g,String(db),{1,y-9,28,18},13.5f,monitorText);
            g.setColour(white.withAlpha(0.15f));
            g.drawLine(left,y,left+width,y);
        }
        for (int hz : {20,100,500,2000,8000,20000})
        {
            const float x = left+columnFor((float)hz);
            g.setColour(white.withAlpha(0.10f));
            g.drawLine(x,top,x,bottom);
            label(g,hz<1000 ? String(hz) : String(hz/1000)+"k",{x-15,bottom+3,30,19},13.5f,monitorText);
        }

        // Draw both fills under both traces. A louder channel must not tint
        // the other channel's line or cover its cursor marker.
        Path traces[2];
        for (int ch=0; ch<2; ++ch)
        {
            const auto& values = levels[ch];
            if (*std::max_element(values.begin(),values.end()) <= floorDb) continue;
            const auto colour = channels[ch];
            auto& curve = traces[ch];
            curve.preallocateSpace(3*(width+1));
            curve.startNewSubPath(left,yFor(values.front()));
            for (int i=1; i<=width; ++i) curve.lineTo(left+i,yFor(values[i]));
            Path fill = curve;
            fill.lineTo(left+width,bottom);
            fill.lineTo(left,bottom);
            fill.closeSubPath();
            g.setGradientFill(ColourGradient(colour.withAlpha(0.40f),0,top,colour.withAlpha(0.04f),0,bottom,false));
            g.fillPath(fill);
        }
        // Adjacent points are one logical pixel apart. A bevel avoids
        // tessellating hundreds of circular joins on every refresh.
        const PathStrokeType pen(1.8f,PathStrokeType::beveled,PathStrokeType::rounded);
        for (int ch=0; ch<2; ++ch)
            if (!traces[ch].isEmpty())
            {
                g.setColour(channels[ch]);
                g.strokePath(traces[ch],pen);
            }

        if (cursor >= 0)
        {
            g.setColour(white.withAlpha(0.6f));
            g.drawLine(left+cursor,top,left+cursor,bottom);
            const float hz = frequency((float)cursor);
            label(g,hz<1000 ? String(roundToInt(hz))+" Hz" : String(hz/1000,2)+" kHz",
                  {156,204,79,27},14,white,true,Justification::centredRight);
        }
        else label(g,tr(*this,"spectrum.hoverHint"),{98,204,137,27},13.5f,monitorText,false,Justification::centredRight);

        for (int ch=0; ch<2; ++ch)
        {
            const auto colour = channels[ch];
            const float x = 5.0f+ch*(cursor>=0 ? 76 : 44);
            g.setColour(colour);
            g.fillEllipse(x,214,8,8);
            label(g,ch ? "R" : "L",{x+10,204,15,27},14,white,true);
            if (cursor>=0)
            {
                const float db = levels[ch][cursor];
                label(g,db<=floorDb ? String(u8"≤−80") : String(db,1),
                      {x+26,204,46,27},13.5f,white,true,Justification::centredLeft);
                if (db>floorDb)
                {
                    const auto dot = Box(7,7).withCentre({left+cursor,yFor(db)});
                    g.setColour(monitorBottom);
                    g.fillEllipse(dot);
                    g.setColour(colour);
                    g.drawEllipse(dot,2);
                }
            }
        }
    }

    int columnAt(const juce::MouseEvent& e) const
    {
        return e.position.y>=top && e.position.y<=bottom
                       && e.position.x>=left && e.position.x<=left+width
                        ? juce::roundToInt(e.position.x-left) : -1;
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown() || e.getNumberOfClicks()!=1) return;
        const auto index = columnAt(e);
        if (!pinned && index<0) return;
        dragOrigin = index;
        if (!pinned) return pin(index);
        pinned = false;
        cursor = index;
        setMouseCursor(cursor>=0 ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragOrigin<0) return;
        const int index = juce::jlimit(0,width,juce::roundToInt(e.position.x-left));
        if (!pinned && std::abs(index-dragOrigin)<3) return;
        pin(index);
    }
    void mouseUp(const juce::MouseEvent&) override { dragOrigin=-1; }
    bool keyPressed(const juce::KeyPress& k) override
    {
        if (k.getModifiers().isAnyModifierKeyDown()) return false;
        if (k==juce::KeyPress::escapeKey && pinned) pin(-1);
        else if (k==juce::KeyPress::leftKey || k==juce::KeyPress::rightKey)
            pin(cursor<0 ? width/2 : juce::jlimit(0,width,cursor+(k==juce::KeyPress::rightKey ? 1 : -1)));
        else return false;
        return true;
    }
    void pin(int index)
    {
        pinned = index>=0;
        cursor = index;
        setMouseCursor(pinned ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
    void mouseMove(const juce::MouseEvent& e) override
    {
        if (pinned) return;
        const int index = columnAt(e);
        if (cursor == index) return;
        cursor = index;
        setMouseCursor(cursor>=0 ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
    void mouseExit(const juce::MouseEvent&) override
    {
        if (pinned) return;
        cursor = -1;
        setMouseCursor(juce::MouseCursor::NormalCursor);
        repaint();
    }

private:
    bool pinned = false;
    static constexpr float left = 31, top = 51, bottom = 174;
    static float yFor(float db) { return top+(bottom-top)*(db/floorDb); }

    void configure(int hz)
    {
        rate = hz;
        // Keep ~6 Hz bin spacing and ~170 ms of audio at 48, 96 and 192 kHz.
        size = hz>96000 ? 32768 : hz>48000 ? 16384 : 8192;
        samples.setSize(2,size);
        fft.reset(hz>0 ? pffft_new_setup(size,PFFFT_REAL) : nullptr);
        if (!fft) return;
        // Periodic Hann, including the one-sided FFT amplitude correction.
        for (int i=0; i<size; ++i)
            window[i] = (2.0f-2.0f*std::cos(juce::MathConstants<float>::twoPi*i/size))/size;
        for (int i=0; i<=width; ++i) bins[i] = frequency((float)i)*size/rate;
    }

    void analyse(const float* input)
    {
        for (int i=0; i<size; ++i) signal[i] = input[i]*window[i];
        pffft_transform_ordered(fft.get(),signal.data(),signal.data(),scratch.data(),PFFFT_FORWARD);
        // The first complex pair contains DC and Nyquist. Neither is a normal bin.
        signal[0] = 0;
        const int last = std::min(size/2-1,(int)bins.back()+1);
        for (int i=1; i<=last; ++i)
        {
            const float re = signal[2*i], im = signal[2*i+1];
            signal[i] = std::sqrt(re*re+im*im);
        }
        signal[size/2] = 0;
    }

    float bandLevel(int i) const
    {
        const float centre = bins[i];
        if (centre >= size/2) return floorDb;
        // Interpolate between sparse bass bins. Keep narrow treble peaks even
        // where a single pixel covers dozens of FFT bins.
        const int k = (int)centre;
        float peak = std::lerp(signal[k],signal[k+1],centre-k);
        const int first = (int)std::ceil(i==0 ? centre : 0.5f*(bins[i-1]+centre));
        const int last = std::min(size/2-1,(int)(i==width ? centre : 0.5f*(centre+bins[i+1])));
        for (int j=first; j<=last; ++j) peak = std::max(peak,signal[j]);
        return juce::jlimit(floorDb,0.0f,juce::Decibels::gainToDecibels(peak,floorDb));
    }

    SpectrumTap& tap;
    std::unique_ptr<PFFFT_Setup,decltype(&pffft_destroy_setup)> fft { nullptr,pffft_destroy_setup };
    juce::AudioBuffer<float> samples { 2,8192 };
    alignas(16) std::array<float,SpectrumTap::maxWindow> window, signal, scratch;
    std::array<float,width+1> bins;
    std::array<std::array<float,width+1>,2> levels;
    int rate = 0, size = 8192, cursor = -1, idle = 0, dragOrigin = -1;
};
}
