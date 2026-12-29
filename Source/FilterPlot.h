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

struct FilterPlot final : juce::Component, juce::SettableTooltipClient, private juce::Slider::Listener
{
    FilterPlot(State& state, ParameterSlider& frequency, ParameterSlider& gain, ParameterSlider& resonance,
               juce::Colour accent, int band = 0)
        : freq(frequency), level(gain), q(resonance), colour(accent),
          mode(*state.getParameter(defs[dynamicStart[band]].id), [this](float v) { shape = juce::roundToInt(v); repaint(); })
    {
        setComponentID(band == 0 ? juce::String("filterPlot") : "filterPlot" + juce::String(band+1));
        setMouseCursor(juce::MouseCursor::CrosshairCursor);
        for (auto* s : {&freq,&level,&q}) s->addListener(this);
        mode.sendInitialUpdate();
    }

    ~FilterPlot() override
    {
        for (auto* s : {&freq,&level,&q}) s->removeListener(this);
    }

    void setRate(int rate)
    {
        sampleRate = rate >= 44100 && rate <= 192000 ? rate : 48000;
        repaint();
    }

    style::Box plot() const
    {
        return getLocalBounds().toFloat().withTrimmedLeft(32).withTrimmedRight(17)
                                         .withTrimmedTop(11).withTrimmedBottom(24);
    }

    float xFor(double hz) const
    {
        return plot().getX() + plot().getWidth() * (float)freq.valueToProportionOfLength(hz);
    }

    float yFor(double db) const
    {
        return plot().getBottom() - plot().getHeight() * (float)level.valueToProportionOfLength(db);
    }

    // Each plot still edits only its own three sliders. Ghost handles point
    // at other active bands and select them without sending a host gesture.
    struct Marker { ParameterSlider* frequency; ParameterSlider* gain; };
    std::array<Marker,10> markers {};
    int visibleBands = 1;
    std::function<void(int)> pick;
    juce::Point<float> position(int i) const
    {
        const auto& m = markers[i];
        return {xFor(m.frequency->getValue()),yFor(m.gain->getValue())};
    }

    void paint(juce::Graphics& g) override
    {
        using namespace style;
        const auto b = plot();
        g.setColour(wash(colour,0.065f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(),13);
        for (int db : {-12,0,12})
        {
            const float y = yFor(db);
            g.setColour(wash(colour,db == 0 ? 0.38f : 0.17f));
            g.drawLine(b.getX(),y,b.getRight(),y);
            label(g,db > 0 ? "+12" : String(db),{1,y-9,28,18},13,muted);
        }
        for (int hz : {20,100,1000,10000,20000})
        {
            const float x = xFor(hz);
            g.setColour(wash(colour,0.17f));
            g.drawLine(x,b.getY(),x,b.getBottom());
            label(g,hz < 1000 ? String(hz) : String(hz/1000)+"k",{x-15,b.getBottom()+3,30,19},13,muted);
        }
        const FilterResponse response(shape,sampleRate,freq.getValue(),level.getValue(),q.getValue());
        Path curve, overflow;
        bool outside = false;
        for (int i = 0; i <= (int)b.getWidth(); ++i)
        {
            const double hz = freq.proportionOfLengthToValue(i / (double)b.getWidth());
            const auto db = response.decibels(hz);
            const float y = yFor(jlimit(-12.0,12.0,db));
            // A resonant shelf can extend beyond the editable gain scale.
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
        g.setColour(colour.withAlpha(0.15f));
        g.fillPath(area);
        line(g,curve,solid(colour),2.2f);
        if (!overflow.isEmpty()) line(g,overflow,peach,3.0f);
        for (int i=0; i<visibleBands; ++i)
            if (markers[i].frequency && markers[i].frequency!=&freq)
            {
                const auto ghost = Box(10,10).withCentre(position(i));
                g.setColour(white);
                g.fillEllipse(ghost);
                g.setColour(colour.withAlpha(0.78f));
                g.drawEllipse(ghost,1.7f);
            }
        const Point<float> point {xFor(freq.getValue()), yFor(level.getValue())};
        g.setColour(colour.withAlpha(0.38f));
        g.drawLine(point.x,b.getY(),point.x,b.getBottom());
        g.drawLine(b.getX(),point.y,b.getRight(),point.y);
        const auto dot = Box(13,13).withCentre(point);
        g.setColour(colour.withAlpha(0.16f));
        g.fillEllipse(dot.expanded(4));
        g.setColour(solid(colour));
        g.fillEllipse(dot);
        g.setColour(white);
        g.drawEllipse(dot,1.6f);
        g.fillEllipse(dot.reduced(4));
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown() || e.getNumberOfClicks() != 1) return;
        const juce::Point<float> point {xFor(freq.getValue()),yFor(level.getValue())};
        if (pick && e.position.getDistanceFrom(point)>9)
            for (int i=0; i<visibleBands; ++i)
                if (markers[i].frequency!=&freq && e.position.getDistanceFrom(position(i))<=7)
                {
                    pick(i);
                    return;
                }
        offset = e.position.getDistanceFrom(point) <= 9 ? point - e.position : juce::Point<float>();
        xGesture.emplace(freq);
        yGesture.emplace(level);
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!xGesture) return;
        const auto b = plot();
        const auto p = b.getConstrainedPoint(e.position + offset);
        freq.setValue(freq.proportionOfLengthToValue((p.x-b.getX())/b.getWidth()),juce::sendNotificationSync);
        level.setValue(level.proportionOfLengthToValue((b.getBottom()-p.y)/b.getHeight()),juce::sendNotificationSync);
    }

    void mouseUp(const juce::MouseEvent&) override
    {
        yGesture.reset();
        xGesture.reset();
    }

    void visibilityChanged() override
    {
        if (!isShowing()) { yGesture.reset(); xGesture.reset(); }
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown()) return;
        for (auto* s : {&freq,&level})
        {
            juce::Slider::ScopedDragNotification gesture(*s);
            s->setValue(s->getDoubleClickReturnValue(),juce::sendNotificationSync);
        }
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (wheel.deltaY != 0 && !e.mods.isAnyMouseButtonDown())
            q.nudge((wheel.deltaY > 0) != wheel.isReversed ? 1 : -1);
    }

private:
    void sliderValueChanged(juce::Slider*) override { repaint(); }
    ParameterSlider &freq, &level, &q;
    juce::Colour colour;
    int sampleRate = 48000, shape = 0;
    juce::ParameterAttachment mode;
    juce::Point<float> offset;
    std::optional<juce::Slider::ScopedDragNotification> xGesture, yGesture;
};
}
