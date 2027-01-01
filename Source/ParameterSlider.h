#pragma once
#include "Parameters.h"

namespace viperhost::ui
{
struct ParameterSlider;

// Delay the host gesture until the first actual change, including on a
// two-axis control where the user may only want to move one axis.
struct AxisDrag
{
    void begin(ParameterSlider&);
    void set(double);
    void move(double);
    void end() { gesture.reset(); axis = nullptr; }
    ParameterSlider* axis = nullptr;
    double start = 0;
    std::optional<juce::Slider::ScopedDragNotification> gesture;
};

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

    // Only local edits respect neighbouring crossover points. Automation
    // retains the full range, including crossed values in older projects.
    double limitEdit(double value) const
    {
        return editLimits ? editLimits().clipValue(value) : juce::jlimit(getMinimum(),getMaximum(),value);
    }
    double editValue() const { return limitEdit(getValue()); }

    void nudge(int direction)
    {
        if (!isEnabled() || isMouseButtonDown()) return;
        AxisDrag step;
        step.begin(*this);
        step.set(editValue() + direction * getInterval());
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
        setValue(limitEdit(getDoubleClickReturnValue()),juce::sendNotificationSync);
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!isEnabled() || !e.mods.isLeftButtonDown() || e.getNumberOfClicks()!=1) return;
        if (!e.mods.isShiftDown() && !editLimits) return Slider::mouseDown(e);
        // Relative movement prevents a Shift-click on a track from jumping.
        origin = e.position;
        travel = e.mods.isShiftDown() ? 1000.0f : 170.0f;
        preciseDrag.begin(*this);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (!preciseDrag.axis) return Slider::mouseDrag(e);
        const auto delta = e.position-origin;
        const float pixels = isHorizontal() ? delta.x : isVertical() || compact ? -delta.y : delta.x-delta.y;
        preciseDrag.move(preciseDrag.start+pixels/travel);
    }
    void mouseUp(const juce::MouseEvent& e) override
    {
        if (preciseDrag.axis) preciseDrag.end();
        else Slider::mouseUp(e);
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (e.mods.isLeftButtonDown()) resetValue();
    }

    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (!isEnabled() || e.mods.isAnyMouseButtonDown() || preciseDrag.axis) return;
        if (!editLimits && !e.mods.isShiftDown()) return Slider::mouseWheelMove(e,wheel);
        const auto delta = (std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? -wheel.deltaX : wheel.deltaY)
                           * (wheel.isReversed ? -1 : 1);
        if (delta==0) return;
        if (e.mods.isShiftDown()) return nudge(delta>0 ? 1 : -1);
        AxisDrag step;
        step.begin(*this);
        step.move(step.start+delta*0.15);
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
    std::function<juce::Range<double>()> editLimits;
    AxisDrag preciseDrag;
    juce::Point<float> origin;
    float travel = 0;
};

inline void AxisDrag::begin(ParameterSlider& s)
{
    end();
    axis = &s;
    start = s.valueToProportionOfLength(s.editValue());
}
inline void AxisDrag::set(double v)
{
    if (!axis || !axis->isEnabled()) return;
    v = axis->limitEdit(v);
    if (std::abs(v-axis->editValue()) < axis->getInterval()*0.49999) return;
    if (!gesture) gesture.emplace(*axis);
    axis->setValue(v,juce::sendNotificationSync);
}
inline void AxisDrag::move(double p)
{
    if (axis) set(axis->proportionOfLengthToValue(juce::jlimit(0.0,1.0,p)));
}

// The paired slider (or EQ graph) is the Tab stop. Enter opens this field.
struct NumericLabel : juce::Label
{
    explicit NumericLabel(Key k) : key(k)
    {
        setEditable(true,true);
        setWantsKeyboardFocus(false);
    }
    virtual std::optional<float> parse(const juce::String& text) const
    {
        return parseValue(key,text,InputRange::reject);
    }
    void editorShown(juce::TextEditor* editor) override
    {
        Label::editorShown(editor);
        const auto normal = editor->findColour(juce::TextEditor::textColourId);
        editor->onTextChange = [this,editor,normal]
        {
            const auto colour = parse(editor->getText()) ? normal : juce::Colour(0xffb12e4e);
            editor->setColour(juce::TextEditor::textColourId,colour);
            editor->applyColourToAllText(colour);
        };
    }
    const Key key;
};

struct ValueLabel final : NumericLabel
{
    explicit ValueLabel(ParameterSlider& s) : NumericLabel(s.key), slider(s) {}
    std::optional<float> parse(const juce::String& text) const override
    {
        const auto value = NumericLabel::parse(text);
        if (!value || slider.limitEdit(*value)!=*value) return {};
        return value;
    }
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
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (!isBeingEdited() && !drag.axis) slider.mouseWheelMove(e.getEventRelativeTo(&slider),wheel);
    }
    void visibilityChanged() override { if (!isShowing()) drag.end(); }
    ParameterSlider& slider;
    AxisDrag drag;
    float origin = 0, travel = 180;
};
}
