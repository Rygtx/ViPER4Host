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

    bool keyPressed(const juce::KeyPress& press) override
    {
        if (!isEnabled() || press.getModifiers().isAnyModifierKeyDown()) return false;
        if (press == juce::KeyPress::leftKey || press == juce::KeyPress::downKey) nudge(-1);
        else if (press == juce::KeyPress::rightKey || press == juce::KeyPress::upKey) nudge(1);
        else return false;
        return true;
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
    bool logarithmic = false;
};
}
