#pragma once
#include "Controls.h"

namespace viperhost::ui
{
// A press is deliberately transient. Never mimic a bypass parameter edit:
// a host might record it or overwrite it with automation during the hold.
struct DryPreview final : Button
{
    explicit DryPreview(std::atomic<bool>& flag) : Button("dryPreview"), dry(flag)
    {
        setComponentID("dryPreview");
        setMouseCursor(MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus(true);
    }
    ~DryPreview() override { dry.store(false); }

    void setHeld(bool on)
    {
        const bool active = on && isEnabled();
        if (dry.exchange(active) != active)
            repaint();
    }
    void mouseDown(const MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown()) setHeld(true);
    }
    void mouseUp(const MouseEvent&) override { setHeld(false); }
    void focusLost(FocusChangeType) override { setHeld(false); repaint(); }
    void visibilityChanged() override { if (!isShowing()) setHeld(false); }
    void enablementChanged() override { if (!isEnabled()) setHeld(false); repaint(); }
    bool keyPressed(const KeyPress& k) override
    {
        if (k == KeyPress::escapeKey && dry.load()) { setHeld(false); return true; }
        if (k != KeyPress::spaceKey || k.getModifiers().isAnyModifierKeyDown()) return false;
        setHeld(true);
        return true;
    }
    bool keyStateChanged(bool) override
    {
        if (dry.load() && !isMouseButtonDown() && !KeyPress::isKeyCurrentlyDown(KeyPress::spaceKey))
        {
            setHeld(false);
            return true;
        }
        return false;
    }
    void translateControl()
    {
        setTitle(tr(*this,"preview.hold"));
        setTooltip(tr(*this,"preview.hint"));
    }
    void paintButton(Graphics& g,bool over,bool) override
    {
        auto b = getLocalBounds().toFloat().reduced(1.5f);
        const bool held = dry.load();
        const auto col = held ? white : isEnabled() ? accentText(purple) : muted;
        plate(g,b,10,held ? solid(purple) : wash(purple,over ? 0.15f : 0.075f),
              hasKeyboardFocus(false) ? purple : wash(purple,0.25f),0);
        icon(g,headphones,{10,8,16,16},col);
        label(g,tr(*this,held ? "preview.active" : "preview.hold"),b.withTrimmedLeft(22),13.5f,col,true);
    }
    std::atomic<bool>& dry;
};

// Front-panel peak hold, independent of the host's audio and parameter state.
struct Meters final : Button
{
    Meters() : Button("outputPeak")
    {
        setComponentID("outputPeak");
        setMouseCursor(MouseCursor::PointingHandCursor);
        onClick = [this]{ clearHold(); };
    }
    void clearHold()
    {
        for (auto& value : held) value = -60.0f;
        repaint();
    }
    void translateControl()
    {
        setTitle(tr(*this,"meter.title"));
        setTooltip(tr(*this,"meter.hint"));
    }
    void update(std::array<std::atomic<float>,2>& peaks)
    {
        bool changed = false;
        for (int i = 0; i < 2; ++i)
        {
            const float peak = Decibels::gainToDecibels(peaks[i].exchange(0),-60.0f);
            const float now = std::max(peak,db[i]-1.1f);
            changed |= now != db[i] || peak > held[i];
            db[i] = now;
            held[i] = std::max(held[i],peak);
        }
        if (changed) repaint();
    }
    void paintButton(Graphics& g,bool over,bool) override
    {
        const bool overload = held[0] > 0 || held[1] > 0;
        const Colour warning(0xffff9990);
        label(g,tr(*this,"meter.title"),{0,0,120,24},16,white,true,Justification::centredLeft);
        label(g,tr(*this,overload ? "meter.over" : (over || hasKeyboardFocus(false)) ? "meter.hold" : "meter.peak")+"  /  dBFS",{120,0,112,24},13,
              overload ? warning : over ? white : monitorText,true,Justification::centredRight);
        for (int i = 0; i < 2; ++i)
        {
            const float y = 31.0f + i*24;
            label(g,i ? "R" : "L",{0,y,14,20},14,channels[i],true,Justification::centredLeft);
            for (int j = 0; j < 28; ++j)
            {
                const float threshold = -60.0f + (j+1)*60.0f/28;
                const auto c = threshold > -4 ? Colour(0xffff786e) : threshold > -12 ? Colour(0xffffc779) : channels[i];
                g.setColour(db[i] >= threshold ? c : white.withAlpha(0.13f));
                g.fillRoundedRectangle(18+j*5.85f,y+3,4.3f,14,1.2f);
            }
            if (held[i] > -60)
            {
                const float x = 18 + jlimit(0.0f,1.0f,(held[i]+60)/60)*160;
                g.setColour(held[i] > 0 ? warning : white);
                g.fillRoundedRectangle(x,y+1,2.5f,18,1);
            }
            const auto value = over || hasKeyboardFocus(false) ? held[i] : db[i];
            label(g,value <= -60 ? String(u8"≤−60") : String(value,1),{184,y,48,20},
                  14,held[i] > 0 || value >= -0.1f ? warning : white,true,Justification::centredRight);
        }
        if (hasKeyboardFocus(false))
        {
            g.setColour(channels[1]);
            g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1),7,1);
        }
    }
    float db[2] { -60,-60 }, held[2] { -60,-60 };
};
}
