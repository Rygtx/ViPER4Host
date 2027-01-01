#pragma once
#include "Controls.h"

namespace viperhost::ui
{
// Static input/output characteristic before envelope smoothing and makeup.
// With automatic knee, ViPER derives the width from its live gain history.
// Only the threshold is then known, so don't invent a static curve.
struct CompressionPlot final : Component, SettableTooltipClient
{
    explicit CompressionPlot(Card& c) : card(c)
    {
        setComponentID("compressionPlot");
        setMouseCursor(MouseCursor::LeftRightResizeCursor);
    }
    ParameterSlider& threshold() const { return card.control(fetThreshold).slider; }
    ParameterSlider& ratio() const { return card.control(raw ? fetSlope : fetRatio).slider; }
    double amount(double input) const
    {
        const double diff = input-threshold().getValue();
        const double knee = card.control(fetKnee).slider.getValue();
        if (diff>=knee/2) return diff;
        if (diff<=-knee/2) return 0;
        return (diff+knee/2)*(diff+knee/2)/(2*knee);
    }
    double outputAt(double input) const
    {
        const double slope = raw ? ratio().getValue() : 1/ratio().getValue()-1;
        return input+amount(input)*slope;
    }
    Box plot() const { return getLocalBounds().toFloat().withTrimmedLeft(34).withTrimmedRight(20)
                                             .withTrimmedTop(38).withTrimmedBottom(26); }
    float xFor(double v) const { return plot().getRight()+plot().getWidth()*(float)v/48; }
    float yFor(double v) const { return plot().getY()-plot().getHeight()*(float)jlimit(-48.0,0.0,v)/48; }
    bool ratioAvailable() const { return !automatic && amount(0)>0.5; }
    Point<float> handle() const { return {xFor(0),yFor(outputAt(0))}; }
    bool nearRatio(Point<float> p) const { return ratioAvailable() && p.getDistanceFrom(handle())<=11; }
    void setMode(bool autoKnee, bool rawRatio)
    {
        if (automatic!=autoKnee || raw!=rawRatio) drag.end();
        automatic=autoKnee;
        raw=rawRatio;
        repaint();
    }
    void paint(Graphics& g) override
    {
        const auto b = plot();
        g.setColour(wash(pink,0.045f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(),12);
        label(g,tr(*this,automatic ? "compressor.autoKneeHint" : "compressor.transfer"),
              {8,3,(float)getWidth()-16,25},14,ink,true);
        for (int db : {-48,-36,-24,-12,0})
        {
            const float x = xFor(db), y = yFor(db);
            g.setColour(wash(ink,0.10f));
            g.drawLine(x,b.getY(),x,b.getBottom());
            g.drawLine(b.getX(),y,b.getRight(),y);
            label(g,String(db),{x-17,b.getBottom()+2,34,22},13,muted);
            label(g,String(db),{1,y-10,30,20},13,muted);
        }
        const float dash[] {4,4};
        g.setColour(muted.withAlpha(0.5f));
        g.drawDashedLine({b.getBottomLeft(),b.getTopRight()},dash,2,1.5f);
        const double t = threshold().getValue();
        const float x = xFor(t);
        g.setColour(pink.withAlpha(0.54f));
        g.drawLine(x,b.getY(),x,b.getBottom(),1.6f);
        const auto dot = [&g](Point<float> p,Colour c)
        {
            const auto d = Box(14,14).withCentre(p);
            g.setColour(c);
            g.fillEllipse(d);
            g.setColour(white);
            g.drawEllipse(d,1.8f);
            g.fillEllipse(d.reduced(4));
        };
        if (!automatic)
        {
            Path curve;
            curve.startNewSubPath(b.getX(),yFor(outputAt(-48)));
            for (int i=1; i<=(int)b.getWidth(); ++i)
                curve.lineTo(b.getX()+i,yFor(-48.0+48.0*i/b.getWidth()));
            auto fill = curve;
            fill.lineTo(b.getTopRight());
            fill.closeSubPath();
            g.setColour(pink.withAlpha(0.12f));
            g.fillPath(fill);
            line(g,curve,solid(pink),2.5f);
            if (ratioAvailable()) dot(handle(),solid(purple));
        }
        dot({x,yFor(automatic ? t : outputAt(t))},solid(pink));
    }
    void mouseMove(const MouseEvent& e) override
    {
        setMouseCursor(nearRatio(e.position) ? MouseCursor::UpDownResizeCursor : MouseCursor::LeftRightResizeCursor);
    }
    void mouseDown(const MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown() || e.getNumberOfClicks()!=1) return;
        origin=e.position;
        adjustingRatio=nearRatio(origin);
        drag.begin(adjustingRatio ? ratio() : threshold());
        initial=outputAt(0);
        fine=e.mods.isShiftDown();
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (!drag.axis) return;
        const auto delta = (e.position-origin)*(fine ? 0.15f : 1.0f);
        if (!adjustingRatio) drag.move(drag.start+delta.x/plot().getWidth());
        else if (ratioAvailable())
        {
            const double slope = (initial-48*delta.y/plot().getHeight())/amount(0);
            drag.set(raw ? slope : 1/std::max(0.05,1+slope));
        }
    }
    void mouseUp(const MouseEvent&) override { drag.end(); }
    void finish() { drag.end(); }
    void mouseDoubleClick(const MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown()) (nearRatio(e.position) ? ratio() : threshold()).resetValue();
    }
    void visibilityChanged() override { if (!isShowing()) drag.end(); }
private:
    Card& card;
    bool automatic = false, raw = false, adjustingRatio = false, fine = false;
    Point<float> origin;
    double initial = 0;
    AxisDrag drag;
};
}
