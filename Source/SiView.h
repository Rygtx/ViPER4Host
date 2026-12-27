#pragma once

// 立体声声像器的场视图：经典的三频段立体声显示，兼任编辑器。频率沿纵轴
// 向上；两条横线分别是低/中、中/高分频点（纵向拖动）。每个频段横条的
// 宽度就是它的声场宽度（横向拖动）：中心 = 1.0 不变，左缘 = 单声道 (0)，
// 右缘 = 翻倍 (2)。
//
// 取代该分组的五排滑块；区域标签的语言每次绘制时从 APVTS 状态读取，
// 所以 relabelAll 不需要为它写特例。

#include "Localisation.h"
#include "Theme.h"

#include <JuceHeader.h>
#include <array>
#include <cmath>

namespace v4h
{

class SiView : public juce::Component
{
public:
    explicit SiView(juce::AudioProcessorValueTreeState& state)
        : apvts(state)
    {
        setWantsKeyboardFocus(true);
        for (size_t i = 0; i < ids.size(); ++i)
        {
            auto& param = *apvts.getParameter(ids[i]);
            controls[i] = std::make_unique<juce::ParameterAttachment>(
                param, [this](float) { repaint(); }, nullptr);
        }
    }

    ~SiView() override { finishDrag(); }

private:
    static constexpr float minFreq = 20.0f, maxFreq = 20000.0f;
    // 从下往上依次是低频、分频线、中频、分频线、高频。
    static constexpr std::array<const char*, 5> ids {
        "siLowWidth", "siLowCrossover", "siMidWidth", "siHighCrossover", "siHighWidth"
    };
    static constexpr const char* zoneKeys[3] = { "siZoneLow", "siZoneMid", "siZoneHigh" };

    static bool isLine(int index) { return index == 1 || index == 3; }

    float value(int index) const
    {
        return apvts.getRawParameterValue(ids[(size_t) index])->load();
    }

    juce::Rectangle<float> fieldRect() const
    {
        return getLocalBounds().toFloat().reduced(6.0f);
    }
    // 频率沿纵轴从底部 (20 Hz) 到顶部 (20 kHz)，与频谱图一致。
    float yOf(double f) const
    {
        const auto r = fieldRect();
        return r.getBottom() - (float) ((std::log10(f) - std::log10(minFreq))
            / (std::log10(maxFreq) - std::log10(minFreq)) * r.getHeight());
    }
    double freqOf(float y) const
    {
        const auto r = fieldRect();
        return minFreq * std::pow(10.0, (r.getBottom() - y) / r.getHeight()
            * (std::log10(maxFreq) - std::log10(minFreq)));
    }
    juce::Rectangle<float> trackArea() const
    {
        // 左侧频段名和右侧数值各自保留空间，0–2 倍全程可见。
        return fieldRect().withTrimmedLeft(78.0f).withTrimmedRight(65.0f);
    }

    int hit(juce::Point<float> pos) const
    {
        if (!fieldRect().contains(pos))
            return -1;
        const float low = yOf(value(1)), high = yOf(value(3));
        if (std::abs(pos.y - low) < 8.0f)
            return 1;
        if (std::abs(pos.y - high) < 8.0f)
            return 3;
        return pos.y < high ? 4 : pos.y < low ? 2 : 0;
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown())
            return;
        drag = hit(e.position);
        if (drag < 0)
            return;
        selected = drag;
        grabKeyboardFocus();
        controls[(size_t) drag]->beginGesture();
        if (!isLine(drag) && trackArea().contains(e.position))
            mouseDrag(e);
        repaint();
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (drag < 0)
            return;
        const auto track = trackArea();
        const auto next = isLine(drag) ? (float) freqOf(e.position.y)
            : 2.0f * (e.position.x - track.getX()) / track.getWidth();
        controls[(size_t) drag]->setValueAsPartOfGesture(next);
    }

    void finishDrag()
    {
        if (drag >= 0)
            controls[(size_t) drag]->endGesture();
        drag = -1;
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        finishDrag();
        mouseMove(e);
        repaint();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const int index = hit(e.position);
        if (hover == index)
            return;
        hover = index;
        setMouseCursor(isLine(hover) ? juce::MouseCursor::UpDownResizeCursor
            : hover >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        hover = -1;
        repaint();
    }

    void resetControl(int index)
    {
        auto& param = *apvts.getParameter(ids[(size_t) index]);
        controls[(size_t) index]->setValueAsCompleteGesture(param.convertFrom0to1(param.getDefaultValue()));
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (selected >= 0 && !e.mods.isPopupMenu() && hit(e.position) == selected)
            resetControl(selected);
    }

    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }

    bool keyPressed(const juce::KeyPress& key) override
    {
        if (drag >= 0)
            return false;
        const int code = key.getKeyCode();
        if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
        {
            selected = juce::jlimit(0, 4, selected + (code == juce::KeyPress::upKey ? 1 : -1));
            repaint();
            return true;
        }
        if (code == juce::KeyPress::homeKey)
        {
            resetControl(selected);
            return true;
        }
        if (code != juce::KeyPress::leftKey && code != juce::KeyPress::rightKey)
            return false;
        const float step = isLine(selected) ? (selected == 1 ? 1.0f : 10.0f) : 0.01f;
        const float delta = (key.getModifiers().isShiftDown() ? 10.0f : 1.0f) * step;
        controls[(size_t) selected]->setValueAsCompleteGesture(
            value(selected) + (code == juce::KeyPress::rightKey ? delta : -delta));
        return true;
    }

    void paint(juce::Graphics& g) override
    {
        using namespace theme;
        const auto lang = apvts.state.getProperty("uiLanguage", "en").toString();
        const auto r = fieldRect();
        const auto track = trackArea();
        const int active = drag >= 0 ? drag : hover >= 0 ? hover : hasKeyboardFocus(false) ? selected : -1;
        g.setColour(c(scope));
        g.fillRoundedRectangle(r, 10.0f);
        g.setFont(juce::FontOptions(13.0f));
        for (int index : { 0, 2, 4 })
        {
            const float top = index == 4 ? r.getY() : yOf(value(index + 1));
            const float bottom = index == 0 ? r.getBottom() : yOf(value(index - 1));
            const float y = (top + bottom) * 0.5f;
            const float width = value(index);
            const float x = track.getX() + width * track.getWidth() * 0.5f;
            const auto tint = active == index ? cream : mint;
            g.setColour(c(active == index ? cream : scale));
            g.drawFittedText(localisation::tr(lang, zoneKeys[index / 2]),
                { (int) r.getX() + 9, (int) y - 10, 59, 20 }, juce::Justification::centredLeft, 1);
            g.drawText(juce::String(width, 2) + "x",
                juce::Rectangle<float>(track.getRight() + 10, y - 10, 45, 20), juce::Justification::centredRight);
            g.setColour(c(grid));
            g.fillRoundedRectangle(track.getX(), y - 3, track.getWidth(), 6, 3);
            g.setColour(c(scale));
            g.drawVerticalLine(juce::roundToInt(track.getCentreX()), y - 8, y + 8);
            g.setColour(c(tint));
            g.fillRoundedRectangle(track.getX(), y - 3, x - track.getX(), 6, 3);
            g.fillEllipse(x - 6, y - 6, 12, 12);
        }
        for (int line : { 1, 3 })
        {
            const float y = yOf(value(line));
            g.setColour(c(line == active ? cream : scale));
            g.drawLine(r.getX() + 7, y, r.getRight() - 7, y, line == active ? 2.0f : 1.0f);
            g.fillEllipse(r.getX() + 4, y - 3, 6, 6);
            g.fillEllipse(r.getRight() - 10, y - 3, 6, 6);
            auto tag = juce::Rectangle<float>(76, 17).withCentre({ r.getCentreX(), y });
            g.setColour(c(line == active ? cream : grid));
            g.fillRoundedRectangle(tag, 6);
            g.setColour(c(line == active ? scope : panel));
            g.drawText(freqText(value(line)), tag, juce::Justification::centred);
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    int selected = 2, hover = -1, drag = -1;
    std::array<std::unique_ptr<juce::ParameterAttachment>, ids.size()> controls;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SiView)
};

} // namespace v4h
