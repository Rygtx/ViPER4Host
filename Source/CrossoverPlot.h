#pragma once
#include "Controls.h"

namespace viperhost::ui
{
// A single log axis for multiband compression and stereo imaging. Narrow
// bands remain editable through the numeric fields even if two grips coincide.
struct CrossoverPlot final : Component, SettableTooltipClient
{
    explicit CrossoverPlot(Card& card) : owner(card), imager(card.key==imageOn)
    {
        setComponentID(imager ? "widthPlot" : "splitPlot");
        setRepaintsOnMouseActivity(true);
    }
    void configure(int n)
    {
        finish();
        count = n;
        repaint();
    }
    Control& split(int i) const
    {
        return owner.control(imager ? (i==0 ? imageLow : imageHigh) : crossoverKey(count,i));
    }
    ParameterSlider& width(int i) const { return owner.control(offsetKey(lowWidth,i)).slider; }
    float frequency(int i) const
    {
        auto& c = split(i);
        return c.displayedValue ? c.displayedValue() : (float)c.slider.getValue();
    }
    Box plot() const { return getLocalBounds().toFloat().reduced(10,9); }
    float xFor(float hz) const { return plot().getX()+plot().getWidth()*std::log10(hz/20)/3; }
    float edge(int i) const { return xFor(frequency(i)); }
    float yFor(double value) const { return plot().getBottom()-plot().getHeight()*(float)value/200; }
    int region(float x) const
    {
        int i=0;
        while (i<count-1 && x>edge(i)) ++i;
        return i;
    }
    int hit(float x) const
    {
        int index = -1;
        float best = 10;
        for (int i=0; i<count-1; ++i)
        {
            const float dx = std::abs(edge(i)-x);
            if (dx<best || (dx==best && x>edge(i))) { best=dx; index=i; }
        }
        return index;
    }
    void paint(Graphics& g) override
    {
        const auto b = plot();
        const float mid = b.getCentreY();
        const auto c = imager ? owner.colour : purple;
        g.setColour(wash(c,0.055f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(),10);
        for (int i=0; i<count; ++i)
        {
            const float l = i==0 ? b.getX() : edge(i-1);
            const float r = i==count-1 ? b.getRight() : edge(i);
            const float x = (l+r)/2;
            const bool active = i==selected;
            if (imager)
            {
                const float y = yFor(width(i).getValue());
                g.setColour(c.withAlpha(active ? 0.36f : 0.19f));
                g.fillRect(l,std::min(y,mid),r-l,std::abs(y-mid));
                g.setColour(c.withAlpha(0.4f));
                g.drawLine(l,mid,r,mid);
                g.setColour(solid(c));
                g.drawLine(l,y,r,y,2);
                const auto dot = Box(12,12).withCentre({x,y});
                g.setColour(white);
                g.fillEllipse(dot);
                g.setColour(solid(c));
                g.drawEllipse(dot,2);
            }
            else
            {
                const auto area = Box(l,b.getY(),r-l,b.getHeight());
                g.setColour(active ? solid(c) : wash(c,0.08f+0.06f*(i%2)));
                g.fillRect(area);
                if (r-l>32)
                {
                    String name = describe(i);
                    if (GlyphArrangement::getStringWidth(font(13.5f,true),name)>r-l-20) name=String(i+1);
                    label(g,name,area,13.5f,active ? white : ink,true);
                }
            }
        }
        for (int i=0; i<count-1; ++i)
        {
            const auto x = edge(i);
            const bool hot = grip==i || (!drag.axis && over==i);
            g.setColour(hot ? solid(c) : c);
            g.drawLine(x,b.getY()-4,x,b.getBottom()+4,2);
            const auto gripBox = Box(14,22).withCentre({x,mid});
            plate(g,gripBox,6,hot ? solid(c) : white,solid(c),1);
            g.setColour(hot ? white : solid(c));
            for (float dx : {-2.0f,2.0f}) g.drawLine(x+dx,mid-4,x+dx,mid+4,1.5f);
        }
    }
    void mouseMove(const MouseEvent& e) override
    {
        over = hit(e.position.x);
        setMouseCursor(over>=0 ? MouseCursor::LeftRightResizeCursor :
                       imager ? MouseCursor::UpDownResizeCursor : MouseCursor::PointingHandCursor);
        repaint();
    }
    void mouseExit(const MouseEvent&) override { over=-1; repaint(); }
    void mouseDown(const MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown() || e.getNumberOfClicks()!=1) return;
        finish();
        grip = hit(e.position.x);
        start = e.position;
        fine = e.mods.isShiftDown();
        if (grip>=0)
        {
            origin = edge(grip);
            drag.begin(split(grip).slider);
        }
        else
        {
            const int index = region(e.position.x);
            if (imager)
            {
                selected = index;
                drag.begin(width(index));
            }
            else pick(index);
        }
        repaint();
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (!drag.axis) return;
        const auto b = plot();
        const auto delta = (e.position-start)*(fine ? 0.15f : 1.0f);
        if (grip<0) drag.move(drag.start-delta.y/b.getHeight());
        else
        {
            const float p = jlimit(0.0f,1.0f,(origin+delta.x-b.getX())/b.getWidth());
            // Dragging one boundary never pushes a neighbour. The host can
            // still automate crossed raw values, shown at their effective Hz.
            const float min = grip>0 ? frequency(grip-1)+1 : 20;
            const float max = grip<count-2 ? frequency(grip+1)-1 : 20000;
            drag.set(jlimit(min,max,20*std::pow(1000.0f,p)));
        }
    }
    void mouseUp(const MouseEvent&) override { finish(); }
    void mouseDoubleClick(const MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown()) return;
        const int i = hit(e.position.x);
        if (i>=0) split(i).slider.resetValue();
        else if (imager) width(region(e.position.x)).resetValue();
    }
    void visibilityChanged() override { if (!isShowing()) { finish(); over=-1; } }
    void finish()
    {
        drag.end();
        grip=-1;
        if (imager) selected=-1;
        repaint();
    }
    std::function<void(int)> pick;
    std::function<String(int)> describe;
    int selected = -1;
private:
    Card& owner;
    const bool imager;
    int count = 3, grip = -1, over = -1;
    Point<float> start;
    bool fine = false;
    float origin = 0;
    AxisDrag drag;
};

struct ImagerCard final : Card
{
    explicit ImagerCard(State& s)
        : Card(s,imageOn,layers,aqua,{lowWidth,midWidth,highWidth,imageLow,imageHigh}), graph(*this)
    {
        addAndMakeVisible(graph);
        for (auto* c : controls)
            c->slider.onValueChange = [this,c]{ c->refresh(); graph.repaint(); };
    }
    void translateControls() override
    {
        Card::translateControls();
        graph.setTitle(tr(*this,titleOf(imageOn)));
        graph.setTooltip(tr(*this,u8"上下拖动调宽度，左右拖动分界调分频"));
    }
    void resized() override
    {
        toggle->setBounds(getWidth()-67,11,52,35);
        graph.setBounds(16,52,327,67);
        for (int i=0; i<3; ++i) controls[i]->setBounds(12+112*i,120,112,42);
        controls[3]->setBounds(12,164,167,42);
        controls[4]->setBounds(180,164,167,42);
    }
    void finishEdit() override { graph.finish(); }
    CrossoverPlot graph;
};
}
