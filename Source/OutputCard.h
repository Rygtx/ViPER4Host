#pragma once
#include "Controls.h"

namespace viperhost::ui
{
// Show the largest reduction in the last display interval. The audio thread
// publishes only linear values. Conversion to dB and drawing happen here.
struct ReductionMeter final : Component, SettableTooltipClient
{
    void update(std::array<std::atomic<float>,2>& reductions, bool wet)
    {
        bool changed = false;
        for (int ch=0; ch<2; ++ch)
        {
            const float reduction = reductions[ch].exchange(0,std::memory_order_relaxed);
            const int value = wet ? roundToInt(-10*Decibels::gainToDecibels(1-reduction,-96.0f)) : 0;
            changed |= value != tenths[ch];
            tenths[ch] = value;
        }
        if (changed && getParentComponent()->isVisible()) repaint();
    }

    void paint(Graphics& g) override
    {
        const float w = (float)getWidth();
        plate(g,getLocalBounds().toFloat().reduced(1),13,wash(peach,0.045f),wash(peach,0.20f),0);
        label(g,tr(*this,"limiter.reduction"),{12,6,w-24,25},14.5f,ink,true,Justification::centredLeft);
        constexpr float left=32, length=94;
        for (int ch=0; ch<2; ++ch)
        {
            const float y = 34.0f + ch*29;
            label(g,ch==0 ? "L" : "R",{9,y,20,24},14,muted,true);
            g.setColour(wash(muted,0.17f));
            g.fillRoundedRectangle(left,y+8,length,8,4);
            const float db = tenths[ch]*0.1f;
            if (db>0)
            {
                const auto width = jlimit(2.0f,length,db*length/18);
                g.setColour(db>=12 ? solid(pink) : solid(peach));
                g.fillRoundedRectangle(left,y+8,width,8,std::min(width/2,4.0f));
            }
            label(g,String(db,1),{129,y,w-139,24},15,db>0 ? accentText(peach) : muted,true,Justification::centredRight);
        }
        for (int tick=0; tick<=3; ++tick)
            label(g,String(6*tick),{left+tick*length/3-13,91,26,20},12.5f,muted);
        label(g,tr(*this,"limiter.unit"),{12,113,w-24,22},13,muted,false,Justification::centredLeft);
    }

    std::array<int,2> tenths {};
};

struct OutputCard final : Card
{
    explicit OutputCard(State& s) : Card(s,ceiling,shield,peach,{ceiling})
    {
        meter.setComponentID("limiterReduction");
        addAndMakeVisible(meter);
    }
    void translateControls() override
    {
        Card::translateControls();
        meter.setTitle(tr(*this,"limiter.reduction"));
        meter.setTooltip(tr(*this,"limiter.hint"));
    }
    void resized() override
    {
        control(ceiling).setBounds(10,60,135,151);
        meter.setBounds(151,65,188,141);
    }
    void update(std::array<std::atomic<float>,2>& reductions, bool wet)
    {
        meter.update(reductions,wet);
        if (wet==wetPath) return;
        wetPath = wet;
        meter.setAlpha(wet ? 1.0f : 0.6f);
        repaint();
    }
    void paint(Graphics& g) override
    {
        Card::paint(g);
        const Box tag((float)getWidth()-109,15,91,27);
        g.setColour(wash(wetPath ? colour : muted));
        g.fillRoundedRectangle(tag,13);
        label(g,tr(*this,wetPath ? "limiter.wet" : "device.dryOnly"),tag,13.5f,
              wetPath ? accentText(colour) : muted,true);
    }
    ReductionMeter meter;
    bool wetPath = true;
};
}
