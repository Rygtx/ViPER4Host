#pragma once
#include "SpectrumTap.h"
#include "Controls.h"
#include <cstring>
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
        reference.setComponentID("spectrumReference");
        reference.setBounds(136,0,102,30);
        reference.setEnabled(false);
        reference.onClick = [this]
        {
            if (!reference.isEnabled()) return;
            comparing = !comparing;
            if (comparing)
            {
                baseline = levels;
                for (int ch=0; ch<2; ++ch)
                {
                    Path trace;
                    trace.startNewSubPath(left,yFor(baseline[ch][0]));
                    for (int i=1; i<=width; ++i) trace.lineTo(left+i,yFor(baseline[ch][i]));
                    const float dash[] {3,3};
                    PathStrokeType(1.25f,PathStrokeType::beveled).createDashedStroke(dashes[ch],trace,dash,2);
                }
            }
            updateReference();
            repaint();
        };
        addAndMakeVisible(reference);
        tap.setEnabled(true);
    }

    ~Spectrum() override { tap.setEnabled(false); }

    static constexpr int width = 192;
    static constexpr float floorDb = -80;
    static float frequency(float column) { return 20.0f*std::exp2(column*(std::log2(1000.0f)/width)); }
    static float columnFor(float hz) { return width*std::log2(hz/20.0f)/std::log2(1000.0f); }
    float levelAt(int ch, int column) const { return levels[ch][column]; }
    int selectedColumn() const { return cursor; }

    bool hasReference() const { return comparing; }
    std::optional<float> correlation() const { return stereo; }
    String referenceHint() const
    {
        return comparing ? "spectrum.clearHint" : reference.isEnabled() ? "spectrum.captureHint" : "spectrum.empty";
    }
    void translateControl()
    {
        setTitle(tr(*this,"spectrum.title"));
        setTooltip(tr(*this,"spectrum.pinHint"));
        reference.setTitle(tr(*this,comparing ? "spectrum.clear" : "spectrum.capture"));
        reference.setTooltip(tr(*this,referenceHint()));
        reference.repaint();
    }
    std::optional<float> difference(int channel,int column) const
    {
        const float live = levelAt(channel,column), prior = baseline[channel][column];
        if (!comparing || live<=floorDb || prior<=floorDb) return {};
        return live-prior;
    }

    // Called from the editor timer. All windowing, FFT work and decay live here.
    void update(int sampleRate)
    {
        bool dirty = sampleRate != rate;
        if (dirty)
        {
            configure(sampleRate);
            comparing = false;
            updateReference();
        }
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

        const auto* l = samples.getReadPointer(0);
        const auto* r = samples.getReadPointer(1);
        const bool identical = fresh && std::memcmp(l,r,size*sizeof(float))==0;
        stereo = fresh ? phaseCorrelation(l,r,size) : std::nullopt;
        for (int ch=0; ch<2; ++ch)
        {
            const bool active = fresh && fft && samples.getMagnitude(ch,0,size) > 0;
            // Host mono and a settled mono audition have identical FFTs.
            // Keep the visual decay independent when entering mono.
            if (active && !(identical && ch==1)) analyse(samples.getReadPointer(ch));
            for (int i=0; i<=width; ++i)
            {
                auto& last = levels[ch][i];
                const float db = active ? bandLevel(i) : floorDb;
                const float next = std::max(db,last-3.0f);
                dirty |= next != last;
                last = next;
            }
        }
        if (dirty)
        {
            if (!comparing && reference.isEnabled()!=hasSignal()) updateReference();
            repaint();
        }
    }

    void paint(juce::Graphics& g) override
    {
        using namespace style;
        const auto title = comparing && cursor>=0 ? tr(*this,"spectrum.delta")
                         : cursor>=0 ? (pinned ? tr(*this,"spectrum.pinned")+"  ·  dBFS" : String("Hz  /  dBFS"))
                         : getTitle();
        label(g,title,{3,0,131,30},16.5f,pinned ? channels[0] : white,true,Justification::centredLeft);
        drawGrid(g);
        drawTraces(g);
    }

private:
    bool hasSignal() const
    {
        for (const auto& trace : levels)
            if (*std::max_element(trace.begin(),trace.end())>floorDb) return true;
        return false;
    }
    void updateReference()
    {
        reference.setEnabled(comparing || hasSignal());
        reference.setToggleState(comparing,juce::dontSendNotification);
        translateControl();
    }
    void drawGrid(juce::Graphics& g)
    {
        renderGrid(g);
        if (hasKeyboardFocus(false))
        {
            g.setColour(style::channels[1]);
            g.drawRoundedRectangle(1,38,236,162,12,1.2f);
        }
    }
    void renderGrid(juce::Graphics& g) const
    {
        using namespace style;
        g.setColour(Colour(0x5019142b));
        g.fillRoundedRectangle(0,37,238,164,12);
        for (int db : {0,-20,-40,-60,-80})
        {
            const float y = yFor((float)db);
            label(g,String(db),{1,y-9,28,18},13.5f,monitorText);
            g.setColour(white.withAlpha(0.15f));
            g.drawLine(left,y,left+width,y);
        }
        for (int hz : {20,100,500,2000,6000,20000})
        {
            const float x = left+columnFor((float)hz);
            g.setColour(white.withAlpha(0.10f));
            g.drawLine(x,top,x,bottom);
            label(g,hz<1000 ? String(hz) : String(hz/1000)+"k",{x-15,bottom+3,30,19},13.5f,monitorText);
        }

    }
    void drawTraces(juce::Graphics& g) const
    {
        using namespace style;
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
        if (comparing)
            for (int ch=0; ch<2; ++ch)
            {
                if (*std::max_element(baseline[ch].begin(),baseline[ch].end())<=floorDb) continue;
                g.setColour(channels[ch].interpolatedWith(white,0.35f).withAlpha(0.82f));
                g.fillPath(dashes[ch]);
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
            if (pinned) g.fillEllipse(left+cursor-3,top-3,6,6);
            const float hz = frequency((float)cursor);
            label(g,hz<1000 ? String(roundToInt(hz))+" Hz" : String(hz/1000,2)+" kHz",
                  {156,204,79,27},14,white,true,Justification::centredRight);
        }
        else label(g,comparing ? tr(*this,"spectrum.reference") : String("Hz  /  dBFS"),{86,204,149,27},13.5f,monitorText,false,Justification::centredRight);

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
                auto text = db<=floorDb ? String(u8"≤−80") : String(db,1);
                if (comparing)
                {
                    const auto delta = difference(ch,cursor);
                    text = delta ? (*delta>=0.05f ? "+" : "")+String(std::abs(*delta)<0.05f ? 0.0f : *delta,1)
                                 : String(u8"—");
                }
                label(g,text,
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

public:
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
        const int last = std::min(size/2-1,(int)bins.back()+2);
        for (int i=1; i<=last; ++i)
        {
            const float re = signal[2*i], im = signal[2*i+1];
            signal[i] = std::sqrt(re*re+im*im);
        }
        signal[size/2] = 0;

        // A periodic Hann window attenuates a half-bin sinusoid by 1.42 dB.
        // Estimate fractional position from the two adjacent magnitudes.
        // Project each interpolated peak onto the log axis without shifting
        // or boosting the surrounding broadband noise floor.
        refined.fill(0);
        int column = 0;
        for (int k=std::max(2,(int)bins.front()); k<last; ++k)
        {
            const float a=signal[k-1], b=signal[k], c=signal[k+1];
            if (b<0.00008f || b<a || b<=c) continue;
            const float offset = 2*(c-a)/(a+2*b+c);
            const float bin = k+offset;
            if (!std::isfinite(bin) || bin<bins.front()-0.01f || bin>bins.back()+0.01f) continue;
            while (column<width && bin>0.5f*(bins[column]+bins[column+1])) ++column;
            // Taylor expansion of pi*x*(1-x*x)/sin(pi*x), |x| <= 0.5.
            const float x = offset*offset;
            const float correction = 1+x*(0.644934f+x*(0.249132f+x*0.077938f));
            refined[column] = std::max(refined[column],b*correction);
        }
    }

    float bandLevel(int i) const
    {
        const float centre = bins[i];
        if (centre >= size/2) return floorDb;
        // Interpolate between sparse bass bins. Keep narrow treble peaks even
        // where a single pixel covers dozens of FFT bins.
        const int k = (int)centre;
        float peak = std::max(refined[i],std::lerp(signal[k],signal[k+1],centre-k));
        const int first = (int)std::ceil(i==0 ? centre : 0.5f*(bins[i-1]+centre));
        const int last = std::min(size/2-1,(int)(i==width ? centre : 0.5f*(centre+bins[i+1])));
        for (int j=first; j<=last; ++j) peak = std::max(peak,signal[j]);
        return juce::jlimit(floorDb,0.0f,juce::Decibels::gainToDecibels(peak,floorDb));
    }

    static std::optional<float> phaseCorrelation(const float* l,const float* r,int n)
    {
        // Normalised zero-lag correlation, removing DC on both channels.
        // Double sums retain precision with quiet audio on a DC offset.
        double a=0,b=0,aa=0,bb=0,ab=0;
        for (int i=0;i<n;++i)
        {
            const double x=l[i], y=r[i];
            a+=x; b+=y;
            aa+=x*x; bb+=y*y; ab+=x*y;
        }
        aa-=a*a/n;
        bb-=b*b/n;
        ab-=a*b/n;
        // Avoid an unstable reading on silence or on a single active side.
        if (!(aa>n*1.0e-8 && bb>n*1.0e-8)) return {};
        return static_cast<float>(std::clamp(ab/std::sqrt(aa*bb),-1.0,1.0));
    }

    std::optional<float> stereo;
    SpectrumTap& tap;
    Action reference { "spectrum.capture",[this](Graphics& g,Box b,bool over,bool active)
    {
        const auto tint = active ? channels[1] : white;
        g.setColour(tint.withAlpha(over ? 0.24f : 0.12f));
        g.fillRoundedRectangle(b.reduced(1),9);
        const auto col = !reference.isEnabled() ? monitorText : active ? channels[1] : white;
        g.setColour(col);
        g.drawEllipse(9,10,10,10,1.5f);
        if (active) g.fillEllipse(12,13,4,4);
        label(g,reference.getTitle(),b.withTrimmedLeft(20).withTrimmedRight(3),13.5f,col,true);
    }};
    bool comparing = false;
    std::array<std::array<float,width+1>,2> baseline {};
    juce::Path dashes[2];
    std::unique_ptr<PFFFT_Setup,decltype(&pffft_destroy_setup)> fft { nullptr,pffft_destroy_setup };
    juce::AudioBuffer<float> samples { 2,8192 };
    alignas(16) std::array<float,SpectrumTap::maxWindow> window, signal, scratch;
    std::array<float,width+1> bins, refined;
    std::array<std::array<float,width+1>,2> levels;
    int rate = 0, size = 8192, cursor = -1, idle = 0, dragOrigin = -1;
};
}
