#pragma once

// 多段压缩器的分频条：一条对数频率轴，可拖动的手柄就是分频点；手柄之间
// 的区间就是频段，点击某个区间选中该频段（编辑器会把详情行重新绑定到它）。
// 与 EqCurve 同一套交互方式，但没有增益轴——纵向只用来放手柄。

#include "Theme.h"

#include <JuceHeader.h>
#include <cmath>
#include <vector>

namespace v4h
{

class XoverStrip : public juce::Component
{
public:
    explicit XoverStrip(juce::AudioProcessorValueTreeState& state)
        : apvts(state)
    {
        setWantsKeyboardFocus(true);
    }

    ~XoverStrip() override { finishDrag(); }

    // `bands` 个频段需要 bands-1 个分频参数（mbcCross1..N）。
    void setBands(int bands)
    {
        const int nextCount = juce::jlimit(1, 5, bands);
        if (bandCount == nextCount)
            return;
        finishDrag();
        hoverCross = -1;
        bandCount = nextCount;
        selected = juce::jlimit(0, bandCount - 1, selected);
        attachments.clear();
        for (int c = 1; c < bandCount; ++c)
        {
            attachments.push_back(std::make_unique<juce::ParameterAttachment>(
                *apvts.getParameter("mbcCross" + juce::String(c)),
                [this](float) { repaint(); }, nullptr));
        }
        repaint();
    }

    void setSelectedBand(int index)
    {
        if (index >= 0 && index < bandCount && selected != index)
        {
            selected = index;
            repaint();
        }
    }

    // 各频段的实时增益衰减（负 dB 值），由编辑器的量表传入。
    void setBandGrDb(const float* gr) { bandGrDb = gr; }

    std::function<void(int)> onSelect;

private:
    static constexpr float minFreq = 20.0f, maxFreq = 20000.0f;
    static constexpr int barH = 34; // 条带内部可交互条的高度

    juce::RangedAudioParameter* rp(const juce::String& id) const
    {
        return dynamic_cast<juce::RangedAudioParameter*>(apvts.getParameter(id));
    }
    float crossValue(int c) const
    {
        auto* p = rp("mbcCross" + juce::String(c));
        return p != nullptr ? p->convertFrom0to1(p->getValue()) : 1000.0f;
    }

    juce::Rectangle<float> bar() const
    {
        auto b = getLocalBounds().toFloat();
        return b.withY((b.getHeight() - barH) * 0.5f).withHeight((float) barH)
            .withTrimmedLeft(6.0f).withTrimmedRight(6.0f);
    }
    float xOf(double f) const
    {
        const auto b = bar();
        return b.getX() + (float) ((std::log10(f) - std::log10(minFreq))
            / (std::log10(maxFreq) - std::log10(minFreq)) * b.getWidth());
    }
    double freqOf(float x) const
    {
        const auto b = bar();
        return minFreq * std::pow(10.0, (x - b.getX()) / b.getWidth()
            * (std::log10(maxFreq) - std::log10(minFreq)));
    }
    // 手柄频率钳制在相邻手柄之间。
    float clampedFreq(int c, float f) const
    {
        const float lo = c > 1 ? crossValue(c - 1) : minFreq;
        const float hi = c < bandCount - 1 ? crossValue(c + 1) : maxFreq;
        // 留出手柄间隙。旧预设若已有交叠，允许往外拖开。
        if (lo >= hi)
            return crossValue(c);
        const float margin = juce::jmin(12.0f, (xOf(hi) - xOf(lo)) * 0.25f);
        return juce::jlimit((float) freqOf(xOf(lo) + margin), (float) freqOf(xOf(hi) - margin), f);
    }

    int pickHandle(juce::Point<float> pos) const
    {
        const auto b = bar();
        if (pos.y < b.getY() - 6.0f || pos.y > b.getBottom() + 6.0f)
            return -1;
        int best = -1;
        float bestD = 12.0f * 12.0f;
        for (int c = 1; c < bandCount; ++c)
        {
            const float d = std::abs(pos.x - xOf(crossValue(c)));
            if (d * d < bestD)
            {
                bestD = d * d;
                best = c;
            }
        }
        return best;
    }
    int pickBand(juce::Point<float> pos) const
    {
        for (int b = 0; b < bandCount; ++b)
        {
            const float lo = b == 0 ? 0.0f : xOf(crossValue(b));
            const float hi = b == bandCount - 1 ? (float) getWidth() : xOf(crossValue(b + 1));
            if (pos.x >= lo && pos.x < hi)
                return b;
        }
        return -1;
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            grRange = grRange >= 48.0f ? 12.0f : grRange * 2.0f; // 12 -> 24 -> 48
            repaint();
            return;
        }
        if (!e.mods.isLeftButtonDown())
            return;
        dragCross = pickHandle(e.position);
        if (dragCross > 0)
        {
            startX = xOf(crossValue(dragCross));
            attachments[(size_t) dragCross - 1]->beginGesture();
        }
        else
        {
            const int band = pickBand(e.position);
            if (band >= 0 && band != selected)
            {
                setSelectedBand(band);
                if (onSelect)
                    onSelect(selected);
            }
        }
    }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragCross <= 0)
            return;
        const float hz = (float) freqOf(startX + e.getDistanceFromDragStartX());
        attachments[(size_t) dragCross - 1]->setValueAsPartOfGesture(clampedFreq(dragCross, hz));
    }

    void finishDrag()
    {
        if (dragCross > 0)
            attachments[(size_t) dragCross - 1]->endGesture();
        dragCross = -1;
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        finishDrag();
        mouseMove(e);
        repaint();
    }

    void focusGained(FocusChangeType) override { repaint(); }
    void focusLost(FocusChangeType) override { repaint(); }

    bool keyPressed(const juce::KeyPress& key) override
    {
        const int code = key.getKeyCode();
        if (dragCross > 0 || (code != juce::KeyPress::leftKey && code != juce::KeyPress::rightKey))
            return false;
        const int next = selected + (code == juce::KeyPress::rightKey ? 1 : -1);
        if (next >= 0 && next < bandCount)
        {
            setSelectedBand(next);
            if (onSelect)
                onSelect(selected);
        }
        return true;
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const int h = dragCross > 0 ? dragCross : pickHandle(e.position);
        if (h == hoverCross)
            return;
        hoverCross = h;
        setMouseCursor(h > 0 ? juce::MouseCursor::LeftRightResizeCursor
                             : juce::MouseCursor::PointingHandCursor);
        repaint();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        hoverCross = -1;
        repaint();
    }

    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        const int c = pickHandle(e.position);
        if (c <= 0 || e.mods.isPopupMenu())
            return;
        if (auto* p = rp("mbcCross" + juce::String(c)))
            attachments[(size_t) c - 1]->setValueAsCompleteGesture(
                clampedFreq(c, p->convertFrom0to1(p->getDefaultValue())));
    }

    void paint(juce::Graphics& g) override
    {
        using namespace theme;
        const auto b = bar();
        bool grOver = false; // 任一频段超出量程
        g.setColour(c(scope));
        g.fillRoundedRectangle(b, 9.0f);

        g.setFont(juce::Font(juce::FontOptions(11.5f)));
        const float fTicks[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000 };
        const char* fLabels[] = { "50", "100", "200", "500", "1k", "2k", "5k", "10k" };
        for (int i = 0; i < 8; ++i)
        {
            const float x = xOf(fTicks[i]);
            g.setColour(c(grid));
            g.fillRect(juce::Rectangle<float>(x, b.getY(), 1.0f, b.getHeight()));
            g.setColour(c(textDim));
            g.drawText(fLabels[i], juce::Rectangle<float>(x - 20.0f, b.getBottom(), 40.0f, 13.0f),
                juce::Justification::centred);
        }

        // 频段：编号居中显示在每个区间里；选中区间加一层底色
        for (int band = 0; band < bandCount; ++band)
        {
            const float lo = band == 0 ? b.getX() : xOf(crossValue(band));
            const float hi = band == bandCount - 1 ? b.getRight() : xOf(crossValue(band + 1));
            if (hi <= lo)
                continue;
            if (band == selected)
            {
                g.setColour(c(mint).withAlpha(hasKeyboardFocus(false) ? 0.32f : 0.20f));
                g.fillRoundedRectangle(lo, b.getY(), hi - lo, b.getHeight(), 6.0f);
            }
            // 该频段的实时增益衰减柱（0..-grRange dB -> 柱高），超量程变红
            if (bandGrDb != nullptr)
            {
                const float raw = -bandGrDb[band];
                const float grDb = juce::jlimit(0.0f, grRange, raw);
                const float h = grDb / grRange * (b.getHeight() - 8.0f);
                if (raw > grRange)
                    grOver = true;
                if (h > 1.0f)
                {
                    g.setColour(c(raw > grRange ? danger : gr));
                    const float x = (lo + hi) * 0.5f + juce::jmin(12.0f, (hi - lo) * 0.25f);
                    g.fillRect(x - 2.0f, b.getBottom() - 4.0f - h, 4.0f, h);
                }
            }
            if (hi - lo > 20.0f)
            {
                g.setColour(band == selected ? c(cream) : c(scale));
                g.drawText(juce::String(band + 1), juce::Rectangle<float>(lo, b.getY(), hi - lo, b.getHeight()),
                    juce::Justification::centred);
            }
        }

        // 分频手柄
        for (int cros = 1; cros < bandCount; ++cros)
        {
            const float x = xOf(crossValue(cros));
            const bool active = cros == dragCross || cros == hoverCross;
            g.setColour(active ? c(cream) : c(panel));
            g.fillRect(juce::Rectangle<float>(x - 1.0f, b.getY() + 3.0f, 2.0f, b.getHeight() - 6.0f));
            g.fillEllipse(x - 4.5f, b.getCentreY() - 4.5f, 9.0f, 9.0f);
            g.setColour(c(mint));
            g.drawEllipse(x - 4.5f, b.getCentreY() - 4.5f, 9.0f, 9.0f, 1.4f);
        }

        // 悬停 / 拖动中手柄的读数
        const int rb = dragCross > 0 ? dragCross : hoverCross;
        if (rb > 0)
        {
            g.setColour(c(textBright));
            g.drawText(freqText(crossValue(rb)),
                juce::Rectangle<float>(b.getX(), 0.0f, b.getWidth(), b.getY() + 2.0f),
                juce::Justification::centredRight);
        }
        else if (bandGrDb != nullptr)
        {
            // 空闲时右上角显示 GR 量程（右键循环切换），超量程时变红
            g.setColour(c(grOver ? accent : textDim));
            g.drawText("GR " + juce::String(static_cast<int>(grRange)) + " dB",
                juce::Rectangle<float>(b.getX(), 0.0f, b.getWidth(), b.getY() + 2.0f),
                juce::Justification::centredRight);
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    int bandCount = 0, selected = 0, hoverCross = -1, dragCross = -1;
    float startX = 0.0f;
    float grRange = 24.0f;
    const float* bandGrDb = nullptr;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> attachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XoverStrip)
};

} // namespace v4h
