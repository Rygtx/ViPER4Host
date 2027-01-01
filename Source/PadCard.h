#pragma once
#include "Controls.h"

namespace viperhost::ui
{
// Both axes use exactly the same (possibly logarithmic) travel as their
// individual text controls. A fixed-frequency mode leaves only Y editable.
struct XYPad final : Component, SettableTooltipClient, private Slider::Listener
{
    XYPad(ParameterSlider& x, ParameterSlider& y, Colour c) : horizontal(x), vertical(y), colour(c)
    {
        setComponentID(String(defs[x.key].id)+"Pad");
        setRepaintsOnMouseActivity(true);
        for (auto* slider : {&horizontal,&vertical}) slider->addListener(this);
        setMouseCursor(MouseCursor::CrosshairCursor);
    }
    ~XYPad() override
    {
        finish();
        for (auto* slider : {&horizontal,&vertical}) slider->removeListener(this);
    }
    Box plot() const { return getLocalBounds().toFloat().reduced(14,10); }
    Point<float> point() const
    {
        const auto b = plot();
        const double x = horizontal.isEnabled() ? horizontal.valueToProportionOfLength(horizontal.getValue()) : 0.5;
        return {b.getX()+b.getWidth()*(float)x,
                b.getBottom()-b.getHeight()*(float)vertical.valueToProportionOfLength(vertical.getValue())};
    }
    void paint(Graphics& g) override
    {
        const auto b = plot();
        const auto p = point();
        const bool both = horizontal.isEnabled();
        g.setColour(wash(colour,0.06f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(),12);
        g.setColour(wash(colour,0.16f));
        for (int i=0; i<=4; ++i)
        {
            const float x = b.getX()+i*b.getWidth()/4, y = b.getY()+i*b.getHeight()/4;
            if (both) g.drawLine(x,b.getY(),x,b.getBottom());
            g.drawLine(b.getX(),y,b.getRight(),y);
        }
        g.setGradientFill(ColourGradient(colour.withAlpha(0.18f),p.x,p.y,colour.withAlpha(0.0f),p.x,b.getBottom()+1,false));
        g.fillRect(b.withTop(p.y));
        g.setColour(colour.withAlpha(0.68f));
        g.drawLine(p.x,b.getY(),p.x,b.getBottom(),1.5f);
        g.drawLine(b.getX(),p.y,b.getRight(),p.y,1.5f);
        // Project each coordinate onto its corresponding axis.
        g.setColour(solid(colour));
        if (both) g.fillRoundedRectangle(p.x-4,b.getBottom()+2,8,3,1.5f);
        g.fillRoundedRectangle(b.getX()-6,p.y-4,3,8,1.5f);
        const auto dot = Box(14,14).withCentre(p);
        g.setColour(colour.withAlpha(isMouseOverOrDragging() ? 0.26f : 0.15f));
        g.fillEllipse(dot.expanded(4));
        g.setColour(solid(colour));
        g.fillEllipse(dot);
        g.setColour(white);
        g.drawEllipse(dot,1.8f);
        g.fillEllipse(dot.reduced(4));
    }
    void mouseDown(const MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown() || e.getNumberOfClicks()!=1) return;
        start = e.position;
        fine = e.mods.isShiftDown();
        relative = fine || start.getDistanceFrom(point())<=10;
        moved = false;
        if (horizontal.isEnabled()) xDrag.begin(horizontal);
        yDrag.begin(vertical);
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (!yDrag.axis) return;
        if (!relative && !moved && start.getDistanceFrom(e.position)<3) return;
        moved = true;
        const auto b = plot();
        const auto delta = (e.position-start)*(fine ? 0.15f : 1.0f);
        xDrag.move(relative ? xDrag.start+delta.x/b.getWidth() : (e.position.x-b.getX())/b.getWidth());
        yDrag.move(relative ? yDrag.start-delta.y/b.getHeight() : (b.getBottom()-e.position.y)/b.getHeight());
    }
    void mouseUp(const MouseEvent&) override { finish(); }
    void mouseDoubleClick(const MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown()) { horizontal.resetValue(); vertical.resetValue(); }
    }
    void visibilityChanged() override { if (!isShowing()) finish(); }
    void finish() { xDrag.end(); yDrag.end(); }
    void sliderValueChanged(Slider*) override { repaint(); }
    ParameterSlider &horizontal, &vertical;
    Colour colour;
    AxisDrag xDrag,yDrag;
    Point<float> start;
    bool fine = false, relative = false, moved = false;
};

struct PadCard final : Card
{
    PadCard(State& s, Key k, Icon glyph, Colour c, std::initializer_list<Key> knobs, Key mode)
        : Card(s,k,glyph,c,knobs,mode), pad(controls[0]->slider,controls[1]->slider,c)
    {
        addAndMakeVisible(pad);
        controls[0]->axis = "X";
        controls[1]->axis = "Y";
        if (ramp)
        {
            fixed = std::make_unique<ParameterAttachment>(*s.getParameter(defs[mode].id),
                [this](float v)
                {
                    pad.finish();
                    pad.setMouseCursor(v>=1.5f ? MouseCursor::UpDownResizeCursor : MouseCursor::CrosshairCursor);
                    pad.repaint();
                });
            fixed->sendInitialUpdate();
        }
    }
    void translateControls() override
    {
        Card::translateControls();
        const auto axes = controls[0]->displayName()+"     "+controls[1]->displayName();
        pad.setTitle(axes);
        pad.setTooltip(axes+"   /   "+tr(*this,"hint.reset"));
    }
    void resized() override
    {
        const bool bass = compactBass();
        toggle->setBounds(getWidth()-(bass ? 59 : 67),11,52,35);
        const int right = key==fieldOn ? 235 : getWidth()-(bass ? 12 : 18);
        const int left = bass ? 12 : 18;
        const int bottom = bass ? 161 : getHeight()-(choices ? 62 : 17);
        const int top = bass ? 48 : 52;
        pad.setBounds(left,top,right-left,bottom-top-45);
        for (int i=0; i<2; ++i)
            controls[i]->setBounds(left-4+i*(right-left+8)/2,bottom-43,(right-left+8)/2,43);
        if (key==fieldOn) control(centre).setBounds(240,55,105,137);
        if (ramp)
        {
            choices->setBounds(6,168,getWidth()-12,40);
            ramp->setBounds((getWidth()-138)/2,215,138,36);
        }
        else if (key==psyOn)
        {
            control(psyOriginal).setBounds(10,164,getWidth()-20,46);
            choices->setBounds(70,215,getWidth()-82,36);
        }
        else if (choices) choices->setBounds(20,getHeight()-55,getWidth()-40,36);
    }
    void finishEdit() override { pad.finish(); }
    XYPad pad;
    std::unique_ptr<ParameterAttachment> fixed;
};
}
