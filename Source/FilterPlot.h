#pragma once
#include "ParameterSlider.h"
#include "Style.h"

namespace viperhost::ui
{
// Magnitude of ViPER's MultiBiquad at the requested gain, before envelope scaling.
// Warping both frequencies keeps the curve accurate close to Nyquist.
struct FilterResponse
{
    FilterResponse(int type, double rate, double centreHz, double db, double q)
        : shape(type), radians(juce::MathConstants<double>::pi / rate),
          centre(std::tan(radians * centreHz)), a(std::pow(10.0,db/40.0)),
          damping(type == 0 ? 1/(q*q) : a*((a + 1/a)*(1/q - 1) + 2)) {}

    double decibels(double hz) const
    {
        const auto square = [](double v) { return v*v; };
        const auto r = square(std::tan(radians * hz) / centre);
        const auto b = damping * r;
        if (shape == 0)
        {
            const auto t = square(1-r);
            return 10 * std::log10((t + b*a*a) / (t + b/(a*a)));
        }
        const auto low = square(a-r) + b, high = square(1-a*r) + b;
        return 10 * std::log10(a*a * (shape == 1 ? low/high : high/low));
    }

    int shape;
    double radians, centre, a, damping;
};

// A single canvas keeps mouse capture when a drag starts on another band.
struct FilterPlot final : juce::Component, juce::SettableTooltipClient, private juce::Slider::Listener
{
    struct Marker
    {
        ParameterSlider *frequency, *gain, *q;
        int shape = 0;
    };
    FilterPlot()
    {
        setComponentID("filterPlot");
        setMouseCursor(juce::MouseCursor::CrosshairCursor);
    }
    ~FilterPlot() override
    {
        finish();
        for (auto& m : markers)
            for (auto* s : {m.frequency,m.gain,m.q}) if (s) s->removeListener(this);
    }
    void addBand(State& state, int i, ParameterSlider& frequency, ParameterSlider& level, ParameterSlider& q)
    {
        markers[i] = {&frequency,&level,&q};
        for (auto* s : {&frequency,&level,&q}) s->addListener(this);
        modes.add(new juce::ParameterAttachment(*state.getParameter(defs[dynamicStart[i]].id),
            [this,i](float v){ markers[i].shape = juce::roundToInt(v); repaint(); }))->sendInitialUpdate();
    }
    void setRate(int rate)
    {
        sampleRate = rate >= 44100 && rate <= 192000 ? rate : 48000;
        repaint();
    }
    void show(int index, int count)
    {
        if (selected!=index || visibleBands!=count) finish();
        selected = index;
        visibleBands = count;
        hover = -1;
        repaint();
    }
    style::Box plot() const
    {
        return getLocalBounds().toFloat().withTrimmedLeft(42).withTrimmedRight(24)
                                         .withTrimmedTop(11).withTrimmedBottom(22);
    }
    float xFor(double hz) const
    {
        return plot().getX() + plot().getWidth() * (float)markers[0].frequency->valueToProportionOfLength(hz);
    }
    float yFor(double db) const
    {
        return plot().getBottom() - plot().getHeight() * (float)markers[0].gain->valueToProportionOfLength(db);
    }
    juce::Point<float> position(int i) const
    {
        const auto& m = markers[i];
        return {xFor(m.frequency->getValue()),yFor(m.gain->getValue())};
    }
    int nodeAt(juce::Point<float> p) const
    {
        int result = -1;
        float best = 10;
        for (int i=0; i<visibleBands; ++i)
        {
            const float d = p.getDistanceFrom(position(i));
            if (d<best || (d==best && i==selected)) { result=i; best=d; }
        }
        return result;
    }
    void paint(juce::Graphics& g) override
    {
        using namespace style;
        const auto b = plot();
        g.setColour(wash(purple,0.06f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(),12);
        for (int db : {-12,-6,0,6,12})
        {
            if (std::abs(db)==6 && b.getHeight()<100) continue;
            const float y = yFor(db);
            g.setColour(wash(purple,db == 0 ? 0.38f : 0.17f));
            g.drawLine(b.getX(),y,b.getRight(),y);
            label(g,db==0 ? "0 dB" : (db>0 ? "+" : "")+String(db),{1,y-9,36,18},13,muted);
        }
        for (int hz : {20,50,100,200,500,1000,2000,5000,10000,20000})
        {
            const float x = xFor(hz);
            g.setColour(wash(purple,0.15f));
            g.drawLine(x,b.getY(),x,b.getBottom());
            label(g,hz < 1000 ? String(hz) : String(hz/1000)+"k",{x-16,b.getBottom()+2,32,19},13,muted);
        }
        const auto& m = markers[selected];
        const FilterResponse response(m.shape,sampleRate,m.frequency->getValue(),m.gain->getValue(),m.q->getValue());
        Path curve, overflow;
        bool outside = false;
        for (int i = 0; i <= (int)b.getWidth(); ++i)
        {
            const double hz = m.frequency->proportionOfLengthToValue(i / (double)b.getWidth());
            const auto db = response.decibels(hz);
            const float y = yFor(jlimit(-12.0,12.0,db));
            const bool clipped = std::abs(db) > 12.001;
            if (clipped)
            {
                if (!outside) overflow.startNewSubPath(b.getX()+i,y);
                overflow.lineTo(b.getX()+i+1,y);
            }
            outside = clipped;
            if (i == 0) curve.startNewSubPath(b.getX(),y); else curve.lineTo(b.getX()+i,y);
        }
        Path area = curve;
        area.lineTo(b.getRight(),yFor(0));
        area.lineTo(b.getX(),yFor(0));
        area.closeSubPath();
        g.setColour(purple.withAlpha(0.15f));
        g.fillPath(area);
        line(g,curve,solid(purple),2.2f);
        if (!overflow.isEmpty()) line(g,overflow,peach,3.0f);
        const auto p = position(selected);
        g.setColour(purple.withAlpha(0.38f));
        g.drawLine(p.x,b.getY(),p.x,b.getBottom());
        for (int j=1; j<=visibleBands; ++j)
        {
            const int i = (selected+j)%visibleBands;
            const bool active = i==selected;
            const float d = active || hover==i ? 14.0f : 11.0f;
            const auto dot = Box(d,d).withCentre(position(i));
            if (active || hover==i)
            {
                g.setColour(purple.withAlpha(0.16f));
                g.fillEllipse(dot.expanded(4));
            }
            g.setColour(active ? solid(purple) : white);
            g.fillEllipse(dot);
            g.setColour(active ? white : purple);
            g.drawEllipse(dot,1.7f);
            if (active) g.fillEllipse(dot.reduced(4));
        }
        if (hover>=0 || xDrag.axis)
        {
            const int index = xDrag.axis ? selected : hover;
            const auto& marker = markers[index];
            auto pt = position(index);
            const auto bubble = Box(jlimit(3.0f,(float)getWidth()-163,pt.x-80),
                                    pt.y>b.getCentreY() ? pt.y-34 : pt.y+10,160,23);
            g.setColour(ink);
            g.fillRoundedRectangle(bubble,8);
            label(g,"#"+String(index+1)+"   "+defs[filterFreq].format((float)marker.frequency->getValue())
                     +"   "+defs[filterGain].format((float)marker.gain->getValue()),bubble,13,white,true);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const int i = nodeAt(e.position);
        if (i!=hover) { hover=i; repaint(); }
    }
    void mouseExit(const juce::MouseEvent&) override { hover=-1; repaint(); }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown() || e.getNumberOfClicks()!=1) return;
        const int hit = nodeAt(e.position);
        if (hit>=0 && hit!=selected) pick(hit);
        auto& m = markers[selected];
        fine = e.mods.isShiftDown();
        relative = fine || hit>=0;
        start = e.position;
        xDrag.begin(*m.frequency);
        yDrag.begin(*m.gain);
        hover=-1;
        repaint();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!xDrag.axis) return;
        const auto b = plot();
        const auto delta = (e.position-start)*(fine ? 0.15f : 1.0f);
        xDrag.move(relative ? xDrag.start+delta.x/b.getWidth() : (e.position.x-b.getX())/b.getWidth());
        yDrag.move(relative ? yDrag.start-delta.y/b.getHeight() : (b.getBottom()-e.position.y)/b.getHeight());
    }
    void finish() { xDrag.end(); yDrag.end(); repaint(); }
    void mouseUp(const juce::MouseEvent&) override { finish(); }
    void visibilityChanged() override { if (!isShowing()) { finish(); hover=-1; } }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown()) return;
        finish();
        const int hit = nodeAt(e.position);
        if (hit>=0 && hit!=selected) pick(hit);
        markers[selected].frequency->resetValue();
        markers[selected].gain->resetValue();
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (wheel.deltaY==0 || e.mods.isAnyMouseButtonDown()) return;
        const int hit = nodeAt(e.position);
        if (hit>=0 && hit!=selected) pick(hit);
        markers[selected].q->nudge((wheel.deltaY > 0) != wheel.isReversed ? 1 : -1);
    }

    int selected = 0, visibleBands = 1;
    std::function<void(int)> pick;
private:
    void sliderValueChanged(juce::Slider*) override { repaint(); }
    std::array<Marker,10> markers {};
    juce::OwnedArray<juce::ParameterAttachment> modes;
    int sampleRate = 48000, hover = -1;
    juce::Point<float> start;
    bool fine = false, relative = false;
    AxisDrag xDrag, yDrag;
};
}
