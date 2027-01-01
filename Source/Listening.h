#pragma once
#include "Controls.h"

namespace viperhost::ui
{
// A press is deliberately transient. Never mimic a bypass parameter edit:
// a host might record it or overwrite it with automation during the hold.
struct ListenButton final : Button
{
    ListenButton(std::atomic<bool>& flag, bool foldDown) :
        Button(foldDown ? "monoPreview" : "dryPreview"), heldFlag(flag), mono(foldDown)
    {
        setComponentID(getName());
        setMouseCursor(MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus(true);
    }
    ~ListenButton() override { heldFlag.store(false); }

    void setHeld(bool on)
    {
        const bool active = on && isEnabled();
        if (heldFlag.exchange(active) != active)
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
        if (k == KeyPress::escapeKey && heldFlag.load()) { setHeld(false); return true; }
        if (k != KeyPress::spaceKey || k.getModifiers().isAnyModifierKeyDown()) return false;
        setHeld(true);
        return true;
    }
    bool keyStateChanged(bool) override
    {
        if (heldFlag.load() && !isMouseButtonDown() && !KeyPress::isKeyCurrentlyDown(KeyPress::spaceKey))
        {
            setHeld(false);
            return true;
        }
        return false;
    }
    void translateControl()
    {
        setTitle(tr(*this,mono ? "mono.hold" : "preview.hold"));
        setTooltip(tr(*this,mono ? "mono.hint" : "preview.hint"));
    }
    void paintButton(Graphics& g,bool over,bool) override
    {
        auto b = getLocalBounds().toFloat().reduced(1.5f);
        const bool held = heldFlag.load();
        if (mono)
        {
            const auto edge = hasKeyboardFocus(false) ? white : channels[1].withAlpha(over ? 0.9f : 0.45f);
            plate(g,b,9,held ? channels[1] : white.withAlpha(over ? 0.16f : 0.07f),edge,0);
            label(g,held ? tr(*this,"mono.active") : getTitle(),b,13.5f,held ? ink : white,true);
            return;
        }
        const auto col = held ? white : isEnabled() ? accentText(purple) : muted;
        plate(g,b,10,held ? solid(purple) : wash(purple,over ? 0.15f : 0.075f),
              hasKeyboardFocus(false) ? purple : wash(purple,0.25f),0);
        icon(g,headphones,{10,8,16,16},col);
        label(g,tr(*this,held ? "preview.active" : "preview.hold"),b.withTrimmedLeft(22),13.5f,col,true);
    }
    std::atomic<bool>& heldFlag;
    const bool mono;
};

struct CorrelationMeter final : Component, SettableTooltipClient
{
    CorrelationMeter() { setComponentID("correlation"); }
    void translateControl()
    {
        setTitle(tr(*this,"phase.title"));
        setTooltip(tr(*this,"phase.hint"));
        repaint();
    }
    static String format(int value)
    {
        if (value==missing) return String(u8"—");
        return (value>0 ? "+" : "") + String(0.01*value,2);
    }
    void update(std::optional<float> correlation)
    {
        const int next = correlation ? roundToInt(*correlation*100) : missing;
        if (next==reading) return;
        reading = next;
        setDescription(format(reading));
        repaint();
    }
    void paint(Graphics& g) override
    {
        const float w = (float)getWidth();
        const Colour warn(0xffffab8c);
        label(g,getTitle(),{0,0,w-45,22},13.5f,monitorText,true,Justification::centredLeft);
        label(g,format(reading),{w-48,0,48,22},14,reading<0 ? warn : white,true,Justification::centredRight);
        const auto bar = Box(3,25,w-6,4);
        const float mid = bar.getCentreX();
        g.setColour(white.withAlpha(0.18f));
        g.fillRoundedRectangle(bar,2);
        g.setColour(monitorText);
        g.fillRect(mid-0.5f,23.0f,1.0f,8.0f);
        if (reading==missing) return;
        const float x = mid+reading*bar.getWidth()/200.0f;
        g.setColour(reading<0 ? warn : channels[1]);
        g.fillRect(std::min(mid,x),bar.getY(),std::abs(x-mid),bar.getHeight());
        g.fillEllipse(x-3,24,6,6);
    }
    static constexpr int missing = 101;
    int reading = missing;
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
