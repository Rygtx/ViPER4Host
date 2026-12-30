#pragma once
#include "Parameters.h"

namespace viperhost::ui
{
// Only change the editor's travel. Host automation keeps the original ranges.
struct ParameterSlider final : juce::Slider
{
    explicit ParameterSlider(Key k) : key(k)
    {
        const auto unit = juce::String(defs[k].unit).trim();
        logarithmic = unit == "Hz" || unit == "ms" || unit == "s" || unit == ":1" || dynamicField(k,filterQ)
                      || k == bassGain || k == monoGain || k == playMax;
        setWantsKeyboardFocus(true);
    }

    double valueToProportionOfLength(double v) override
    {
        if (!logarithmic || v <= getMinimum() || v >= getMaximum())
            return Slider::valueToProportionOfLength(v);
        // Give the low-pass filter a reachable Off position at zero.
        const double offset = getMinimum() == 0 ? getInterval() : 0.0;
        return std::log((v + offset) / (getMinimum() + offset))
             / std::log((getMaximum() + offset) / (getMinimum() + offset));
    }

    double proportionOfLengthToValue(double p) override
    {
        if (!logarithmic || p <= 0 || p >= 1) return Slider::proportionOfLengthToValue(p);
        const double offset = getMinimum() == 0 ? getInterval() : 0.0;
        return (getMinimum() + offset) * std::pow((getMaximum() + offset) / (getMinimum() + offset), p)
             - offset;
    }

    void nudge(int direction)
    {
        if (!isEnabled() || isMouseButtonDown()) return;
        ScopedDragNotification gesture(*this);
        setValue(getValue() + direction * getInterval(),juce::sendNotificationSync);
    }

    void paint(juce::Graphics& g) override
    {
        if (!compact) Slider::paint(g);
        else if (isMouseOverOrDragging())
        {
            g.setColour(findColour(juce::Slider::trackColourId).withAlpha(0.09f));
            g.fillRoundedRectangle(getLocalBounds().toFloat(),6);
        }
    }

    bool keyPressed(const juce::KeyPress& press) override
    {
        if (!isEnabled() || press.getModifiers().isAnyModifierKeyDown()) return false;
        if (press == juce::KeyPress::leftKey || press == juce::KeyPress::downKey) nudge(-1);
        else if (press == juce::KeyPress::rightKey || press == juce::KeyPress::upKey) nudge(1);
        else if (press == juce::KeyPress::homeKey) resetValue();
        else if (press == juce::KeyPress::returnKey && typeValue) typeValue();
        else return false;
        return true;
    }

    void resetValue()
    {
        if (!isEnabled()) return;
        ScopedDragNotification gesture(*this);
        setValue(getDoubleClickReturnValue(),juce::sendNotificationSync);
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (!e.mods.isShiftDown()) return Slider::mouseWheelMove(e,wheel);
        const float delta = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? -wheel.deltaX : wheel.deltaY;
        if (delta != 0 && !e.mods.isAnyMouseButtonDown()) nudge((delta > 0) != wheel.isReversed ? 1 : -1);
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        if (!hasKeyboardFocus(false)) return;
        g.setColour(findColour(juce::Slider::trackColourId).withAlpha(0.65f));
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1),8,1.2f);
    }

    const Key key;
    bool logarithmic = false, compact = false;
    std::function<void()> typeValue;
};

// Preserve the slider's own scale, snapping, host attachment and drag lifetime
// for custom controls. A click that only selects a point makes no gesture.
struct AxisDrag
{
    using Slider = juce::Slider;
    void begin(ParameterSlider& s)
    {
        end();
        axis = &s;
        start = s.valueToProportionOfLength(s.getValue());
    }
    void set(double v)
    {
        if (!axis || !axis->isEnabled()) return;
        v = juce::jlimit(axis->getMinimum(),axis->getMaximum(),v);
        if (std::abs(v-axis->getValue()) < axis->getInterval()*0.49999) return;
        if (!gesture) gesture.emplace(*axis);
        axis->setValue(v,juce::sendNotificationSync);
    }
    void move(double p)
    {
        if (axis) set(axis->proportionOfLengthToValue(juce::jlimit(0.0,1.0,p)));
    }
    void end() { gesture.reset(); axis = nullptr; }
    ParameterSlider* axis = nullptr;
    double start = 0;
    std::optional<Slider::ScopedDragNotification> gesture;
};

struct ValueLabel final : juce::Label
{
    explicit ValueLabel(ParameterSlider& s) : slider(s) {}
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown() && isEnabled() && !isBeingEdited())
        {
            drag.begin(slider);
            origin = e.position.y;
            travel = e.mods.isShiftDown() ? 1000.0f : 180.0f;
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        const auto delta = origin-e.position.y;
        if (drag.axis && (drag.gesture || std::abs(delta)>=3))
            drag.move(drag.start+delta/travel);
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        const bool moved = drag.gesture.has_value();
        drag.end();
        if (!moved) Label::mouseUp(e);
    }
    void visibilityChanged() override { if (!isShowing()) drag.end(); }
    ParameterSlider& slider;
    AxisDrag drag;
    float origin = 0, travel = 180;
};
}
