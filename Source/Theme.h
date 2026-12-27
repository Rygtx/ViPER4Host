#pragma once

#include <JuceHeader.h>

namespace v4h
{
namespace theme
{
// 编辑区用浅色，仪表沿用独立的深底配色，避免曲线与刻度失去对比。
constexpr uint32_t background = 0xfffff5f8;
constexpr uint32_t header = 0xfffffcfd;
constexpr uint32_t panel = 0xffffffff;
constexpr uint32_t panelHeader = 0xfffff0f5;
constexpr uint32_t panelLight = 0xfff4effc;
constexpr uint32_t outline = 0xff544062;
constexpr uint32_t hairline = 0xffe2d5e8;
constexpr uint32_t field = 0xfffbf8ff;
constexpr uint32_t accent = 0xffdf427c;
constexpr uint32_t focusEdge = 0xff942859;
constexpr uint32_t errorText = 0xffb32349;
constexpr uint32_t pink = 0xffff8eb7;
constexpr uint32_t mint = 0xff77e5cf;
constexpr uint32_t cream = 0xffffdf80;
constexpr uint32_t lilac = 0xffc8afff;
constexpr uint32_t text = 0xff554367;
constexpr uint32_t textBright = 0xff39294f;
constexpr uint32_t textDim = 0xff796889;
constexpr uint32_t shadow = 0x324f315f;
constexpr uint32_t scope = 0xff372d50;
constexpr uint32_t grid = 0xff594c72;
constexpr uint32_t scale = 0xffd5c8ee;
constexpr uint32_t gr = 0xffffc867;
constexpr uint32_t danger = 0xffff637e;
constexpr int comboTextPad = 10;
constexpr int titleHeight = 46;
constexpr int cardShadow = 3;

inline juce::Colour c(uint32_t v) { return juce::Colour(v); }
inline juce::Colour controlEdge(const juce::Component& control, bool hovered, uint32_t normal = outline)
{
    if (!control.isEnabled())
        return c(hairline);
    if (control.hasKeyboardFocus(true))
        return c(focusEdge);
    return c(hovered ? accent : normal);
}

inline juce::PathStrokeType stroke(float weight)
{
    return { weight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded };
}

inline void plate(juce::Graphics& g, juce::Rectangle<float> area, float radius,
    juce::Colour fill, juce::Colour edge, float thickness = 1.5f, float depth = 0.0f)
{
    auto r = area.withTrimmedBottom(depth).reduced(thickness * 0.5f);
    if (depth > 0.0f)
    {
        g.setColour(c(shadow));
        g.fillRoundedRectangle(r.translated(0.0f, depth), radius);
    }
    g.setColour(fill);
    g.fillRoundedRectangle(r, radius);
    g.setColour(edge);
    g.drawRoundedRectangle(r, radius, thickness);
}

inline void chevron(juce::Graphics& g, float x, float y, bool open)
{
    juce::Path p;
    p.startNewSubPath(x - 4.0f, y - 2.0f);
    p.lineTo(x, y + 2.0f);
    p.lineTo(x + 4.0f, y - 2.0f);
    g.strokePath(p, stroke(2.0f), open ? juce::AffineTransform()
                                     : juce::AffineTransform::rotation(-juce::MathConstants<float>::halfPi, x, y));
}

inline void star(juce::Graphics& g, float x, float y, float r, uint32_t tint, bool outlineStar = false)
{
    juce::Path p;
    p.addStar({ x, y }, outlineStar ? 5 : 4, r * (outlineStar ? 0.58f : 0.32f), r, outlineStar ? 0.23f : 0.0f);
    g.setColour(c(tint));
    g.fillPath(p);
    if (outlineStar)
    {
        g.setColour(c(outline));
        g.strokePath(p, stroke(1.5f));
    }
}
} // namespace theme

// 通用格式化：1234 Hz -> "1.23 kHz"，870 -> "870 Hz"（去掉末尾多余的 0）。
inline juce::String freqText(float f)
{
    if (f >= 1000.0f)
    {
        auto s = juce::String(f / 1000.0f, 2);
        while (s.containsChar('.') && (s.endsWithChar('0') || s.endsWithChar('.')))
            s = s.dropLastCharacters(1);
        return s + " kHz";
    }
    return juce::String(juce::roundToInt(f)) + " Hz";
}

// 滑块编辑时保持字段外框，避免内嵌 TextEditor 的矩形边框溢出。
class ValueField final : public juce::Label
{
public:
    ValueField()
    {
        // 库里默认工厂(SliderLabelComp)定的对齐/键盘类型,替换后要保持一致。
        setJustificationType(juce::Justification::centred);
        setKeyboardType(juce::TextInputTarget::decimalKeyboard);
        setBorderSize(juce::BorderSize<int>(0, 5, 0, 5));
        setRepaintsOnMouseActivity(true);
    }

    juce::MouseCursor getMouseCursor() override
    {
        return isEnabled() && isEditable() ? juce::MouseCursor::IBeamCursor
                                           : juce::MouseCursor::NormalCursor;
    }

    void paint(juce::Graphics& g) override
    {
        using namespace theme;
        auto b = getLocalBounds().toFloat().reduced(0.5f);
        const bool hot = isEnabled() && isEditable() && isMouseOver(true);
        plate(g, b, 8.0f, c(hot ? panelHeader : field), controlEdge(*this, hot, hairline),
            isBeingEdited() ? 2.0f : 1.5f);
        juce::Label::paint(g); // 文字仍走 LookAndFeel（背景描边都是透明）
    }

    juce::TextEditor* createEditorComponent() override
    {
        auto* ed = juce::Label::createEditorComponent();
        ed->setBorder(getBorderSize());
        ed->setIndents(0, 0);
        ed->setJustification(getJustificationType());
        ed->setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        ed->setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        ed->setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        return ed;
    }
};

class ViperLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    ViperLookAndFeel()
    {
        using namespace theme;
        using juce::LookAndFeel_V4;

        setColour(juce::ResizableWindow::backgroundColourId, c(background));
        // 纯文本标签（背景透明）；滑块数值框画成圆角小字段（见下面
        // ValueField / createSliderTextBox），颜色 id 在 Slider::textBox* 里设。
        setColour(juce::Label::textColourId, c(text));
        setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textWhenEditingColourId, c(textBright));
        setColour(juce::Label::backgroundWhenEditingColourId, c(field));

        setColour(juce::Slider::textBoxTextColourId, c(textBright));
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxHighlightColourId, c(accent).withAlpha(0.35f));
        setColour(juce::Slider::trackColourId, c(accent));

        setColour(juce::ComboBox::backgroundColourId, c(field));
        setColour(juce::ComboBox::outlineColourId, c(hairline));
        setColour(juce::ComboBox::textColourId, c(text));
        setColour(juce::ComboBox::arrowColourId, c(textDim));
        setColour(juce::ComboBox::focusedOutlineColourId, c(accent).withAlpha(0.7f));

        // 0.99 而非 1.0：弹层窗口按"背景色是否不透明"决定是否逐像素透明
        // （juce_PopupMenu.cpp 的 setOpaque），完全-opaque 的颜色会让圆角
        // 外露出窗口白底；0.99 视觉无差但启用透明。
        setColour(juce::PopupMenu::backgroundColourId, c(panel).withAlpha(0.99f));
        setColour(juce::PopupMenu::textColourId, c(text));
        setColour(juce::PopupMenu::headerTextColourId, c(textBright));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, c(panelHeader));
        setColour(juce::PopupMenu::highlightedTextColourId, c(textBright));

        setColour(juce::TextButton::buttonColourId, c(panelLight));
        setColour(juce::TextButton::buttonOnColourId, c(accent));
        setColour(juce::TextButton::textColourOffId, c(text));
        setColour(juce::TextButton::textColourOnId, c(textBright));

        setColour(juce::TextEditor::backgroundColourId, c(field));
        setColour(juce::TextEditor::outlineColourId, c(hairline));
        setColour(juce::TextEditor::focusedOutlineColourId, c(focusEdge));
        setColour(juce::TextEditor::textColourId, c(textBright));
        setColour(juce::TextEditor::highlightColourId, c(accent).withAlpha(0.35f));
        setColour(juce::TextEditor::highlightedTextColourId, c(textBright));

        setColour(juce::AlertWindow::backgroundColourId, c(panel));
        setColour(juce::AlertWindow::outlineColourId, c(outline));
        setColour(juce::AlertWindow::textColourId, c(text));

        setColour(juce::ScrollBar::backgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::ScrollBar::thumbColourId, c(lilac));
    }

    // --- 标签、按钮、下拉框和菜单字体 --------------------------------------

    juce::Font getLabelFont(juce::Label& label) override
    {
        if (dynamic_cast<ValueField*>(&label) != nullptr)
            return label.getFont();
        return withDefaultMetrics(juce::FontOptions(15.0f));
    }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return withDefaultMetrics(juce::FontOptions(15.0f, juce::Font::bold)); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return withDefaultMetrics(juce::FontOptions(15.0f)); }

    // 窄下拉框给长选项留出空间，文字与箭头分区。
    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        auto bounds = box.getLocalBounds().reduced(0, 1);
        bounds.removeFromLeft(theme::comboTextPad);
        bounds.removeFromRight(26);
        label.setBounds(bounds);
        label.setBorderSize({});
        label.setFont(getComboBoxFont(box));
    }

    // V2 默认占位文字用 label 的"自身坐标"画在下拉框原点，忽略 label 实际位置，
    // 导致它与选中文字不同位；这里按 label 实际区域（含其边距）绘制，
    // 占位与选中两条路径共用 positionComboBoxText 定下的同一套几何。
    void drawComboBoxTextWhenNothingSelected(juce::Graphics& g, juce::ComboBox& box, juce::Label& label) override
    {
        g.setFont(getComboBoxFont(box));
        g.setColour(box.findColour(juce::ComboBox::textColourId).withMultipliedAlpha(0.5f));
        g.drawText(box.getTextWhenNothingSelected(),
            label.getBorderSize().subtractedFrom(label.getBoundsInParent()),
            label.getJustificationType());
    }
    juce::Font getPopupMenuFont() override { return withDefaultMetrics(juce::FontOptions(14.0f)); }
    juce::Font getAlertWindowMessageFont() override { return withDefaultMetrics(juce::FontOptions(13.5f)); }

    // --- 弹层重绘：跟上卡片设计语言（V4 继承的默认样式是直角平铺）---------
    // 圆角面板 + 发丝描边；条目高亮内缩圆角、点缀色；勾选用点缀色。
    // 对全部 PopupMenu 生效（预设菜单、语言/选项下拉等）。

    void drawPopupMenuBackgroundWithOptions(juce::Graphics& g, int width, int height,
        const juce::PopupMenu::Options&) override
    {
        using namespace theme;
        auto b = juce::Rectangle<float>(0.0f, 0.0f, (float) width, (float) height).reduced(0.5f);
        g.setColour(c(panel));
        g.fillRoundedRectangle(b, 8.0f);
        g.setColour(c(outline));
        g.drawRoundedRectangle(b, 8.0f, 1.0f);
    }

    int getPopupMenuBorderSizeWithOptions(const juce::PopupMenu::Options&) override { return 8; }

    // 弹层不要阴影：DropShadower 按方形窗口轮廓画灰晕，圆角 + 逐像素透明后
    // 灰晕会从圆角外露出来形成可见边界；无边框平面风（发丝描边定边界）更干净。
    int getMenuWindowFlags() override { return 0; }

    void drawPopupMenuItemWithOptions(juce::Graphics& g, const juce::Rectangle<int>& area,
        bool isHighlighted, const juce::PopupMenu::Item& item,
        const juce::PopupMenu::Options&) override
    {
        using namespace theme;
        const bool highlighted = isHighlighted && item.isEnabled;
        const bool hasSubMenu = item.subMenu != nullptr
            && (item.itemID == 0 || item.subMenu->getNumItems() > 0);

        if (item.isSeparator)
        {
            g.setColour(c(hairline));
            g.drawHorizontalLine(area.getCentreY(),
                (float) area.getX() + 10.0f, (float) area.getRight() - 10.0f);
            return;
        }

        auto r = area.reduced(3);
        if (highlighted)
        {
            g.setColour(c(panelHeader));
            g.fillRoundedRectangle(r.toFloat(), 4.0f);
        }
        const float opacity = item.isEnabled ? 1.0f : 0.45f;
        const auto font = getPopupMenuFont();
        g.setFont(font);

        auto iconArea = r.removeFromLeft((r.getHeight() * 5) / 4).reduced(3).toFloat();
        if (item.image != nullptr)
            item.image->drawWithin(g, iconArea,
                juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize, opacity);
        else if (item.isTicked)
        {
            auto tick = getTickShape(1.0f);
            g.setColour(c(accent).withAlpha(opacity));
            g.fillPath(tick, tick.getTransformToScaleToFit(iconArea, true));
        }

        if (hasSubMenu)
        {
            const auto arrowH = 0.6f * font.getAscent();
            const auto x = (float) r.removeFromRight((int) arrowH).getX();
            const auto halfH = (float) r.getCentreY();
            juce::Path p;
            p.addTriangle(x, halfH - arrowH * 0.5f,
                          x, halfH + arrowH * 0.5f,
                          x + arrowH * 0.6f, halfH);
            g.setColour(c(textDim).withAlpha(opacity));
            g.fillPath(p);
        }

        // 勾选/箭头各自改过画笔颜色，画文字前必须显式恢复文字色，
        // 否则被勾选的行整行变成点缀色。
        r.removeFromRight(3);
        if (item.shortcutKeyDescription.isNotEmpty())
        {
            const auto shortcutWidth = juce::GlyphArrangement::getStringWidthInt(font, item.shortcutKeyDescription);
            g.setColour(c(textDim).withAlpha(opacity));
            g.drawText(item.shortcutKeyDescription, r.removeFromRight(shortcutWidth), juce::Justification::centredRight);
            r.removeFromRight(10);
        }
        g.setColour(c(highlighted ? textBright : text).withAlpha(opacity));
        g.drawFittedText(item.text, r, juce::Justification::centredLeft, 1);
    }

    // 滑块数值编辑框（JUCE 里它是个 Label）：14px，画成圆角小字段。
    juce::Label* createSliderTextBox(juce::Slider& slider) override
    {
        auto* t = new ValueField();
        t->setFont(withDefaultMetrics(juce::FontOptions(14.0f)));
        t->setColour(juce::Label::textColourId, slider.findColour(juce::Slider::textBoxTextColourId));
        t->setColour(juce::TextEditor::highlightColourId, slider.findColour(juce::Slider::textBoxHighlightColourId));
        return t;
    }

    int getSliderThumbRadius(juce::Slider&) override { return 14; }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
        float position, float start, float end, juce::Slider& slider) override
    {
        using namespace theme;
        const float cx = x + w * 0.5f, cy = y + h * 0.5f;
        const float radius = juce::jmin(w, h) * 0.5f - 6;
        if (radius < 5)
            return;
        const auto angle = start + position * (end - start);
        const bool enabled = slider.isEnabled();
        const bool hot = enabled && slider.isMouseOverOrDragging();
        const bool pan = slider.getMinimum() < 0 && slider.getMaximum() > 0;
        const float zero = pan ? start + (float) slider.valueToProportionOfLength(0.0) * (end - start) : start;
        const auto arc = [&](float from, float to, uint32_t colour) {
            juce::Path path;
            path.addCentredArc(cx, cy, radius, radius, 0, from, to, true);
            g.setColour(c(colour));
            g.strokePath(path, stroke(6));
        };
        arc(start, end, hairline);
        const auto tint = !enabled ? hairline : pan ? (angle < zero ? lilac : mint) : pink;
        if (angle != zero)
            arc(juce::jmin(angle, zero), juce::jmax(angle, zero), tint);
        const auto knob = juce::Rectangle<float>(radius * 1.55f, radius * 1.55f).withCentre({ cx, cy });
        g.setColour(c(shadow));
        g.fillEllipse(knob.translated(0, 3));
        g.setColour(c(hot ? panelHeader : field));
        g.fillEllipse(knob);
        g.setColour(controlEdge(slider, hot));
        g.drawEllipse(knob, 2.0f);
        const juce::Point<float> centre(cx, cy);
        g.drawLine({ centre.getPointOnCircumference(radius * 0.45f, angle),
                       centre.getPointOnCircumference(radius * 0.73f, angle) }, 3);
        star(g, cx, cy, juce::jmin(10.0f, radius * 0.36f), tint, enabled);
    }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float sliderPos,
        float, float, juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        using namespace theme;
        // JUCE 的 sliderBounds 已留出拇指半径，直接使用映射后的起止位置。
        if (w <= 0)
            return;
        const float cy = (float) y + 0.5f * h;
        const float start = (float) x, end = start + (float) w;
        const float pos = juce::jlimit(start, end, sliderPos);
        const bool enabled = slider.isEnabled();
        const bool hot = enabled && slider.isMouseOverOrDragging();
        const auto track = juce::Rectangle<float>(start - 2.5f, cy - 3.5f, end - start + 5.0f, 7.0f);
        g.setColour(c(hairline));
        g.fillRoundedRectangle(track, 3.5f);
        const bool bipolar = slider.getMinimum() < 0 && slider.getMaximum() > 0;
        const float zero = bipolar ? slider.getPositionOfValue(0.0) : start;
        if (bipolar)
        {
            g.setColour(c(enabled ? textDim : hairline));
            g.fillRoundedRectangle(zero - 0.75f, cy - 6.0f, 1.5f, 12.0f, 0.75f);
        }
        g.setColour(c(enabled ? (pos < zero ? lilac : pink) : hairline));
        g.fillRoundedRectangle(juce::jmin(zero, pos) - 2.5f, cy - 3.5f,
            std::abs(pos - zero) + 5.0f, 7.0f, 3.5f);
        auto knob = track.withSizeKeepingCentre(17.0f, 17.0f).withCentre({ pos, cy });
        g.setColour(c(shadow));
        g.fillEllipse(knob.translated(0, 2));
        g.setColour(c(hot ? cream : panel));
        g.fillEllipse(knob);
        g.setColour(controlEdge(slider, hot));
        g.drawEllipse(knob, 1.7f);
        star(g, pos, cy, 5.2f, !enabled ? hairline : hot ? textBright : accent);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
        int, int, int, int, juce::ComboBox& box) override
    {
        using namespace theme;
        const bool hot = box.isEnabled() && (box.isMouseOver(true) || isButtonDown || box.isPopupActive());
        plate(g, box.getLocalBounds().toFloat(), 9.0f, c(hot ? panelHeader : panel),
            controlEdge(box, hot, textDim), box.hasKeyboardFocus(true) ? 2.0f : 1.5f);
        g.setColour(c(box.isEnabled() ? text : hairline));
        chevron(g, width - 15.0f, height * 0.5f, true);
    }

    // 通过位置、底色和睁眼 / 闭眼三种线索区分开关状态。
    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& button, bool over, bool down) override
    {
        using namespace theme;
        const auto track = button.getLocalBounds().toFloat().withSizeKeepingCentre(46.0f, 24.0f);
        const bool on = button.getToggleState();
        plate(g, track, 12.0f, c(on ? mint : hairline),
            controlEdge(button, over), button.hasKeyboardFocus(false) ? 2.2f : 1.7f);
        const float x = on ? track.getRight() - 12.0f : track.getX() + 12.0f;
        const float y = track.getCentreY();
        g.setColour(c(down ? cream : panel));
        g.fillEllipse(x - 9.0f, y - 9.0f, 18.0f, 18.0f);
        g.setColour(c(outline));
        g.drawEllipse(x - 9.0f, y - 9.0f, 18.0f, 18.0f, 1.4f);
        for (const auto dx : { -3.2f, 3.2f })
        {
            g.setColour(c(textBright));
            if (on)
                g.fillEllipse(x + dx - 1.0f, y - 2.3f, 2.0f, 3.5f);
            else
                g.fillRoundedRectangle(x + dx - 1.7f, y - 0.8f, 3.4f, 1.5f, 0.7f);
            g.setColour(c(pink));
            g.fillEllipse(x + dx * 1.4f - 1.4f, y + 1.6f, 2.8f, 1.7f);
        }
    }

    void drawGroupComponentOutline(juce::Graphics& g, int, int height,
        const juce::String&, const juce::Justification&, juce::GroupComponent& group) override
    {
        using namespace theme;
        const auto card = group.getLocalBounds().toFloat();
        plate(g, card, 15.0f, c(panel), c(outline), 1.8f, (float) cardShadow);
        if (height > titleHeight + cardShadow)
        {
            g.setColour(c(hairline));
            g.drawHorizontalLine(titleHeight - 1, 15.0f, card.getRight() - 15.0f);
        }
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
        const juce::Colour&, bool over, bool down) override
    {
        using namespace theme;
        const bool active = button.getToggleState();
        auto b = button.getLocalBounds().toFloat();
        plate(g, down ? b.withTrimmedTop(2) : b, 9.0f,
            c(active ? pink : (down ? lilac : over ? panelHeader : panel)),
            controlEdge(button, over), button.hasKeyboardFocus(false) ? 2.0f : 1.6f, down ? 0.0f : 2.0f);
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool down) override
    {
        using namespace theme;
        g.setColour(c(textBright).withAlpha(button.isEnabled() ? 1.0f : 0.5f));
        g.setFont(getTextButtonFont(button, button.getHeight()));
        g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(4, 1).translated(0, down ? 1 : -1),
            juce::Justification::centred, 1);
    }
};
} // namespace v4h
