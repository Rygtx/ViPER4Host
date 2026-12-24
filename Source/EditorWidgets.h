#pragma once

#include "Theme.h"
#include <array>

namespace v4h
{
namespace theme
{
// 使用同一套 24 × 24 轮廓，避免依赖宿主字体里的图标字形。
enum class Icon { input, eq, stage, dynamics, tone, output, file, disc, power, folder, globe };
constexpr uint32_t tints[] = { 0xffffaac7, mint, lilac, cream, 0xffffad94, 0xff8fe0ff };

inline void icon(juce::Graphics& g, Icon kind, float x, float y, float size, uint32_t tint)
{
    juce::Graphics::ScopedSaveState saved(g);
    g.addTransform(juce::AffineTransform::scale(size / 24.0f).translated(x, y));
    juce::Path p;
    const auto line = [&p](float x1, float y1, float x2, float y2) {
        p.startNewSubPath(x1, y1);
        p.lineTo(x2, y2);
    };
    g.setColour(c(tint));
    switch (kind)
    {
        case Icon::input:
            p.startNewSubPath(3, 16);
            p.cubicTo(0, -2, 24, -2, 21, 16);
            p.addRoundedRectangle(2, 12, 6, 9, 2.5f);
            p.addRoundedRectangle(16, 12, 6, 9, 2.5f);
            g.fillRoundedRectangle(2, 12, 6, 9, 2.5f);
            g.fillRoundedRectangle(16, 12, 6, 9, 2.5f);
            break;
        case Icon::eq:
            for (int i = 0; i < 3; ++i)
            {
                const float cx = 5.0f + 7.0f * (float) i;
                const float cy = i == 1 ? 8.0f : 15.0f;
                line(cx, 3, cx, cy - 2.5f);
                line(cx, cy + 2.5f, cx, 21);
                p.addEllipse(cx - 2.5f, cy - 2.5f, 5, 5);
                g.fillEllipse(cx - 2.5f, cy - 2.5f, 5, 5);
            }
            break;
        case Icon::stage:
            g.fillEllipse(5, 5, 14, 14);
            p.addEllipse(5, 5, 14, 14);
            p.startNewSubPath(5, 11);
            p.cubicTo(-9, 27, 33, 6, 19, 8);
            break;
        case Icon::dynamics:
            p.startNewSubPath(2, 13);
            p.lineTo(6, 13);
            p.lineTo(9, 4);
            p.lineTo(14, 20);
            p.lineTo(17, 10);
            p.lineTo(19, 13);
            p.lineTo(22, 13);
            break;
        case Icon::tone:
            p.addStar({ 10, 13 }, 4, 3.2f, 9);
            g.fillPath(p);
            line(18, 3, 18, 8);
            line(15.5f, 5.5f, 20.5f, 5.5f);
            break;
        case Icon::output:
            p.startNewSubPath(2, 9);
            p.lineTo(6, 9);
            p.lineTo(12, 4);
            p.lineTo(12, 20);
            p.lineTo(6, 15);
            p.lineTo(2, 15);
            p.closeSubPath();
            g.fillPath(p);
            p.startNewSubPath(16, 9);
            p.quadraticTo(19, 12, 16, 15);
            p.startNewSubPath(19, 6);
            p.quadraticTo(25, 12, 19, 18);
            break;
        case Icon::file:
            p.addRoundedRectangle(4, 2, 16, 20, 3);
            g.fillPath(p);
            line(8, 9, 16, 9);
            line(8, 14, 13, 14);
            break;
        case Icon::disc:
            p.addEllipse(2, 2, 20, 20);
            g.fillPath(p);
            p.addEllipse(9, 9, 6, 6);
            g.setColour(c(panel));
            g.fillEllipse(9, 9, 6, 6);
            p.startNewSubPath(6, 11);
            p.quadraticTo(7, 7, 10, 6);
            break;
        case Icon::power:
            p.addCentredArc(12, 13, 8, 8, 0, 0.68f, 5.60f, true);
            line(12, 2, 12, 12);
            break;
        case Icon::folder:
            p.startNewSubPath(2, 19);
            p.lineTo(2, 6);
            p.quadraticTo(2, 4, 4, 4);
            p.lineTo(9, 4);
            p.lineTo(12, 7);
            p.lineTo(20, 7);
            p.quadraticTo(22, 7, 22, 9);
            p.lineTo(22, 18);
            p.quadraticTo(22, 20, 20, 20);
            p.lineTo(4, 20);
            p.closeSubPath();
            g.fillPath(p);
            line(3, 10, 21, 10);
            break;
        case Icon::globe:
            p.addEllipse(2, 2, 20, 20);
            p.addEllipse(8, 2, 8, 20);
            line(2, 12, 22, 12);
            break;
    }
    g.setColour(c(textBright));
    g.strokePath(p, stroke(2.1f));
}
} // namespace theme

class TabButton final : public juce::TextButton
{
public:
    int category = 0;
    void setActiveDot(bool on)
    {
        if (hasEffects != on)
        {
            hasEffects = on;
            repaint();
        }
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        using namespace theme;
        const bool selected = getToggleState();
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        if (selected || down)
            plate(g, r, 12, c(pink), c(outline), 1.8f, 3);
        else if (over || hasKeyboardFocus(false))
            plate(g, r, 12, c(panel), c(hairline), 1.0f);
        const float cy = r.getCentreY() - 1;
        const bool compact = getHeight() < 31;
        if (!compact)
            icon(g, static_cast<Icon>(category), 12, cy - 11, 22, selected ? panel : tints[category]);
        g.setFont(getLookAndFeel().withDefaultMetrics(juce::FontOptions(compact ? 13.5f : 16.0f, juce::Font::bold)));
        g.setColour(c(textBright));
        g.drawFittedText(getButtonText(), getLocalBounds().withTrimmedLeft(compact ? 10 : 42)
            .withTrimmedRight(21).translated(0, -1), juce::Justification::centredLeft, 1);
        if (hasEffects)
        {
            g.setColour(c(mint));
            g.fillEllipse(r.getRight() - 17, cy - 4, 8, 8);
            g.setColour(c(outline));
            g.drawEllipse(r.getRight() - 17, cy - 4, 8, 8, 1.5f);
        }
    }
private:
    bool hasEffects = false;
};

class PresetButton final : public juce::Button
{
public:
    PresetButton() : Button({}) {}
    void setPlaceholder(bool isEmpty) { placeholder = isEmpty; repaint(); }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        using namespace theme;
        const auto r = getLocalBounds().toFloat();
        plate(g, r, 9, c(over || down ? panelHeader : panel),
            c(over || hasKeyboardFocus(false) ? accent : outline), 1.6f, 2);
        icon(g, Icon::folder, 10, r.getCentreY() - 11, 20, cream);
        g.setFont(getLookAndFeel().withDefaultMetrics(juce::FontOptions(15.0f, juce::Font::bold)));
        g.setColour(c(placeholder ? theme::text : textBright));
        g.drawText(getButtonText(), r.withTrimmedLeft(38).withTrimmedRight(25).translated(0, -1),
            juce::Justification::centredLeft);
        chevron(g, r.getRight() - 15, r.getCentreY() - 1, true);
    }
private:
    bool placeholder = true;
};

class BypassButton final : public juce::TextButton
{
public:
    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat();
        const bool bypassed = getToggleState();
        plate(g, r, 12.0f, c(bypassed ? cream : over || down ? panelLight : panel),
            c(hasKeyboardFocus(false) ? accent : outline), 1.8f, 3.0f);
        icon(g, Icon::power, 11, r.getCentreY() - 11, 20, mint);
        g.setFont(getLookAndFeel().withDefaultMetrics(juce::FontOptions(15.0f, juce::Font::bold)));
        g.setColour(c(textBright));
        g.drawFittedText(getButtonText(), getLocalBounds().withTrimmedLeft(35).withTrimmedRight(33)
            .translated(0, -1), juce::Justification::centred, 1);
        g.setColour(c(bypassed ? accent : hairline));
        g.fillEllipse(r.getRight() - 24, r.getCentreY() - 6, 10, 10);
        g.setColour(c(outline));
        g.drawEllipse(r.getRight() - 24, r.getCentreY() - 6, 10, 10, 1.5f);
    }
};

// 标题只控制展开状态，右侧独立开关才向宿主发送参数变更。
class FoldButton final : public juce::Button
{
public:
    FoldButton() : Button({}) {}
    theme::Icon glyph = theme::Icon::input;
    uint32_t tint = theme::pink;
    bool foldable = true;

    void paintButton(juce::Graphics& g, bool over, bool) override
    {
        using namespace theme;
        const float cy = getHeight() * 0.5f;
        if (foldable && (over || hasKeyboardFocus(false)))
        {
            g.setColour(c(panelHeader));
            g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(5, 5), 10);
        }
        icon(g, glyph, 15, cy - 11, 22, tint);
        g.setColour(c(textBright));
        g.setFont(getLookAndFeel().withDefaultMetrics(juce::FontOptions(16.5f, juce::Font::bold)));
        g.drawFittedText(getButtonText(), getLocalBounds().withTrimmedLeft(46).withTrimmedRight(36),
            juce::Justification::centredLeft, 1);
        if (foldable)
        {
            g.setColour(c(over ? accent : textDim));
            chevron(g, (float) getWidth() - 18.0f, cy, getToggleState());
        }
    }
};

class FilePad final : public juce::Button, public juce::FileDragAndDropTarget
{
public:
    FilePad() : Button({}) { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    std::function<void(const juce::File&)> onDrop;
    bool convolver = false;
    juce::String label, status;
    bool failed = false;

    bool isInterestedInFileDrag(const juce::StringArray& files) override
    {
        return files.size() == 1 && juce::File(files[0]).hasFileExtension(
            convolver ? "wav;aiff;aif;flac" : "ddc;txt");
    }
    void fileDragEnter(const juce::StringArray&, int, int) override { hovering = true; repaint(); }
    void fileDragExit(const juce::StringArray&) override { hovering = false; repaint(); }
    void filesDropped(const juce::StringArray& files, int, int) override
    {
        fileDragExit(files);
        if (onDrop && isInterestedInFileDrag(files))
            onDrop(juce::File(files[0]));
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        using namespace theme;
        const bool hot = over || down || hovering || hasKeyboardFocus(false);
        auto b = getLocalBounds().toFloat().reduced(1);
        const auto tint = convolver ? pink : mint;
        g.setColour(c(tint).withAlpha(hot ? 0.26f : 0.11f));
        g.fillRoundedRectangle(b, 11);
        juce::Path border, dashes;
        border.addRoundedRectangle(b, 11);
        const float pattern[] = { 5.0f, 4.0f };
        stroke(1.4f).createDashedStroke(dashes, border, pattern, 2);
        g.setColour(c(hot ? accent : textDim).withAlpha(hot ? 1.0f : 0.68f));
        g.fillPath(dashes);

        auto row = getLocalBounds().reduced(13, 0);
        const int buttonWidth = juce::jlimit(104, 150, row.getWidth() / 3);
        auto choose = row.removeFromRight(buttonWidth).withSizeKeepingCentre(buttonWidth, 34);
        plate(g, choose.toFloat(), 9, c(hot ? tint : panel), c(outline), 1.5f, 2.0f);
        g.setFont(getLookAndFeel().withDefaultMetrics(juce::FontOptions(14.0f, juce::Font::bold)));
        g.setColour(c(textBright));
        g.drawFittedText(getButtonText(), choose.reduced(6, 0).translated(0, -1), juce::Justification::centred, 1);
        icon(g, Icon::file, (float) row.getX(), b.getCentreY() - 14, 28, tint);
        row.removeFromLeft(38);
        row.removeFromRight(10);
        const auto heading = row.withSizeKeepingCentre(row.getWidth(), 38);
        g.drawFittedText(label, heading.withHeight(18), juce::Justification::centredLeft, 1);
        g.setColour(c(failed ? accent : theme::text));
        g.setFont(getLookAndFeel().withDefaultMetrics(juce::FontOptions(13.0f)));
        g.drawFittedText(status, heading.withTrimmedTop(19), juce::Justification::centredLeft, 1, 0.78f);
    }
private:
    bool hovering = false;
};

// 和 EQ 共用 128 个对数频带。这里只读消息线程传来的快照，不接触音频线程。
class OutputScope final : public juce::Button
{
public:
    OutputScope() : Button({})
    {
        setClickingTogglesState(true);
        setToggleState(true, juce::dontSendNotification);
        bins.fill(-96.0f);
    }

    void update(const std::array<float, 128>& levels, double rate)
    {
        if (sampleRate == rate && (!getToggleState() || bins == levels))
            return;
        sampleRate = rate;
        bins = levels;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool over, bool) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat();
        plate(g, r, 16, c(scope), c(textBright), 2, 3);
        for (int i = 0; i < 5; ++i)
        {
            const float h = i % 2 == 0 ? (i == 2 ? 18.0f : 7.0f) : 12.0f;
            g.setColour(c(i == 2 ? pink : mint));
            g.fillRoundedRectangle(17.0f + 4.5f * i, 21 - h * 0.5f, 2.6f, h, 1.3f);
        }
        g.setColour(c(panel));
        g.setFont(getLookAndFeel().withDefaultMetrics(juce::FontOptions(15.0f, juce::Font::bold)));
        g.drawFittedText(getButtonText(), { 46, 0, getWidth() - 200, 42 },
            juce::Justification::centredLeft, 1);
        g.setColour(c(mint));
        if (sampleRate > 0.0)
            g.drawText(freqText((float) sampleRate), getWidth() - 143, 0, 101, 42, juce::Justification::centredRight);
        g.setColour(c(over || hasKeyboardFocus(false) ? pink : scale));
        chevron(g, r.getRight() - 21, 21, getToggleState());
        if (!getToggleState() || getHeight() < 95)
            return;
        const auto plot = r.withTrimmedTop(43).withTrimmedBottom(28).withTrimmedLeft(40).withTrimmedRight(25);
        g.setFont(juce::FontOptions(12.0f));
        for (int i = 0; i <= 3; ++i)
        {
            const float y = plot.getY() + plot.getHeight() * ((float) i / 3.0f);
            g.setColour(c(grid));
            g.drawHorizontalLine(juce::roundToInt(y), plot.getX(), plot.getRight());
            g.setColour(c(scale));
            g.drawText(juce::String(-32 * i), juce::Rectangle<float>(4, y - 7, 28, 14),
                juce::Justification::centredRight);
        }
        for (const int hz : { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 })
        {
            const float x = plot.getX() + std::log10((float) hz / 20.0f) * plot.getWidth() / 3.0f;
            g.setColour(c(grid));
            g.drawVerticalLine(juce::roundToInt(x), plot.getY(), plot.getBottom());
            g.setColour(c(scale));
            g.drawText(hz < 1000 ? juce::String(hz) : juce::String(hz / 1000) + "k",
                juce::Rectangle<float>(x - 18, plot.getBottom() + 3, 36, 15), juce::Justification::centred);
        }

        if (*std::max_element(bins.begin(), bins.end()) <= -96.0f)
        {
            // 无信号时画一只趴在基线上的猫，刻度上的读数保持为零。
            const float x = plot.getCentreX();
            const float y = plot.getBottom() - 1.0f;
            juce::Path cat;
            cat.startNewSubPath(x - 22, y);
            cat.lineTo(x - 22, y - 23);
            cat.lineTo(x - 12, y - 16);
            cat.quadraticTo(x, y - 19, x + 12, y - 16);
            cat.lineTo(x + 22, y - 23);
            cat.lineTo(x + 22, y);
            g.setColour(c(mint));
            g.strokePath(cat, stroke(2.0f));
            for (float dx : { -9.0f, 9.0f })
            {
                g.setColour(c(mint));
                g.fillRoundedRectangle(x + dx - 3, y - 10, 6, 2, 1);
                g.setColour(c(pink));
                g.fillRoundedRectangle(x + dx * 1.5f - 2, y - 6, 4, 2, 1);
            }
            g.setColour(c(scale));
            g.drawText("z Z", (int) x + 28, (int) y - 34, 26, 16, juce::Justification::centred);
            star(g, x - 36, y - 21, 5, cream);
        }

        const float binW = plot.getWidth() / (float) bins.size();
        juce::ColourGradient fill(c(pink), 0, plot.getY(), c(mint), 0, plot.getBottom(), false);
        fill.addColour(0.51, c(lilac));
        g.setGradientFill(fill);
        for (size_t i = 0; i < bins.size(); ++i)
        {
            const float h = plot.getHeight() * juce::jlimit(0.0f, 1.0f, 1.0f + bins[i] / 96.0f);
            g.fillRoundedRectangle(plot.getX() + (float) i * binW, plot.getBottom() - h,
                binW - 1, h + 1, 1.0f);
        }
    }

private:
    std::array<float, 128> bins;
    double sampleRate = 0;
};
} // namespace v4h
