#pragma once
#include "Language.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace viperhost::style
{
using namespace juce;
using Box = Rectangle<float>;
inline const Colour ink(0xff3c2e50), muted(0xff716381), rim(0xffe7deee);
inline const Colour pink(0xffe34780), purple(0xff865cda), aqua(0xff13988e), peach(0xffeb7e49);
inline const Colour white(0xfffffefe);
inline const std::array<Colour, 4> accents { pink, purple, aqua, peach };
inline const Colour monitorTop(0xff48375f), monitorBottom(0xff2e263f), monitorText(0xffd7cde8);
inline const std::array<Colour, 2> channels { Colour(0xffff85b2), Colour(0xffbca5ff) };
inline Colour wash(Colour c, float amount = 0.12f) { return white.interpolatedWith(c, amount); }
inline Colour solid(Colour c) { return c.interpolatedWith(ink,0.28f); }
inline Colour accentText(Colour c) { return c.interpolatedWith(ink,c == peach ? 0.48f : 0.38f); }

inline Font font(float height, bool bold = false)
{
    #if JUCE_WINDOWS
    static const auto faces = Font::findAllTypefaceNames();
    static const String face = faces.contains("Noto Sans SC") ? "Noto Sans SC"
                               : faces.contains("Microsoft YaHei UI") ? "Microsoft YaHei UI"
                               : Font::getDefaultSansSerifFontName();
    return Font(FontOptions(face, height * 1.08f, bold ? Font::bold : Font::plain));
    #else
    return Font(FontOptions(height, bold ? Font::bold : Font::plain));
    #endif
}

inline void label(Graphics& g, const String& s, Box b, float size, Colour colour,
                  bool bold = false, Justification align = Justification::centred)
{
    g.setFont(font(size, bold));
    g.setColour(colour);
    g.drawText(s, b, align, true);
}

inline void plate(Graphics& g, Box b, float radius, Colour colour = white, Colour stroke = rim, float shadow = 3)
{
    if (shadow > 0)
    {
        g.setColour(Colour(0x11643780));
        g.fillRoundedRectangle(b.translated(0, shadow), radius);
    }
    g.setColour(colour);
    g.fillRoundedRectangle(b, radius);
    g.setColour(stroke);
    g.drawRoundedRectangle(b, radius, 1.1f);
}

inline void filledButton(Graphics& g, Box b, float radius, Colour c, bool over)
{
    const auto base = solid(c);
    g.setGradientFill(ColourGradient(over ? base.interpolatedWith(c,0.24f) : base,b.getTopLeft(),
                                     base.interpolatedWith(ink,0.14f),b.getBottomRight(),false));
    g.fillRoundedRectangle(b,radius);
}

inline void line(Graphics& g, Path& p, Colour c, float pen = 2)
{
    g.setColour(c);
    g.strokePath(p, PathStrokeType(pen, PathStrokeType::curved, PathStrokeType::rounded));
}

inline void star(Graphics& g, float x, float y, float r, Colour c)
{
    Path p;
    p.addStar({ x, y }, 4, r * 0.34f, r);
    g.setColour(c);
    g.fillPath(p);
}

// Icons share a 24-unit drawing grid.
enum Icon { wave, sparkle, space, equaliser, pulse, headphones, note, heart, tube, reverb,
            speaker, layers, clock, level, power, previous, next, reset, down, shield };
inline void icon(Graphics& g, Icon id, Box area, Colour c)
{
    Path p;
    const auto circle = [&p](float x, float y, float r) { p.addEllipse(x-r, y-r, r*2, r*2); };
    const auto segment = [&p](float x, float y, float u, float v) { p.startNewSubPath(x,y); p.lineTo(u,v); };
    switch (id)
    {
        case wave: for (int i = 0; i < 5; ++i) { const float h[] { 3,6,10,5,2 }; segment(3+i*4.5f,12-h[i],3+i*4.5f,12+h[i]); } break;
        case sparkle: p.addStar({9, 14}, 4, 3, 8); segment(18,2,18,10); segment(14,6,22,6); break;
        case space: circle(12,12,8); p.startNewSubPath(4,12); p.cubicTo(-8,29,37,5,20,11); break;
        case equaliser:
            for (int i = 0; i < 3; ++i)
            {
                const float x = 5.0f + i * 7.0f, y = i == 1 ? 8.0f : 15.0f;
                segment(x,3,x,y-2); segment(x,y+2,x,21); circle(x,y,2.2f);
            } break;
        case pulse: segment(2,12,6,12); p.lineTo(10,3); p.lineTo(14,21); p.lineTo(18,12); p.lineTo(22,12); break;
        case headphones: p.startNewSubPath(3,15); p.cubicTo(2,-1,22,-1,21,15);
            p.addRoundedRectangle(3,12,5,9,2); p.addRoundedRectangle(16,12,5,9,2); break;
        case note: segment(9,16,9,6); p.lineTo(20,3); p.lineTo(20,13);
            circle(6,17,3); circle(17,14,3); segment(9,10,20,7); break;
        case heart: p.startNewSubPath(12,21); p.cubicTo(-8,8,6,-1,12,7);
            p.cubicTo(18,-1,32,8,12,21); break;
        case tube: p.addRoundedRectangle(6,2,12,16,5); segment(9,21,9,18); segment(15,21,15,18);
            segment(9,9,12,13); p.lineTo(15,9); break;
        case reverb: circle(12,12,2); for (int i : { -1,1 }) for (int r : { 6,10 })
            p.addCentredArc(12,12,(float)r,(float)r,0,i*1.57f-0.8f,i*1.57f+0.8f,true); break;
        case speaker: p.addRoundedRectangle(5,2,14,20,3); circle(12,14.5f,4); circle(12,6,1); break;
        case layers: segment(2,8,12,3); p.lineTo(22,8); p.lineTo(12,13); p.closeSubPath();
            segment(2,13,12,18); p.lineTo(22,13); segment(2,17,12,22); p.lineTo(22,17); break;
        case clock: circle(12,12,9); segment(12,7,12,12); p.lineTo(16,14); break;
        case level: segment(3,20,21,20); segment(6,16,6,11); segment(12,16,12,7); segment(18,16,18,3); break;
        case power: p.addCentredArc(12,13,8.6f,8.6f,0,0.6f,5.68f,true); segment(12,2,12,12); break;
        case previous: segment(15,5,8,12); p.lineTo(15,19); break;
        case next: segment(9,5,16,12); p.lineTo(9,19); break;
        case down: segment(5,9,12,16); p.lineTo(19,9); break;
        case reset: p.addCentredArc(12,12,8.3f,8.3f,0,-1.15f,4.05f,true); segment(4,3,4,9); p.lineTo(10,9); break;
        case shield: segment(12,2,20,5); p.cubicTo(21,15,17,19,12,22); p.cubicTo(7,19,3,15,4,5);
            p.closeSubPath(); segment(8,11,11,14); p.lineTo(16,9); break;
    }
    p.applyTransform(AffineTransform::scale(area.getWidth() / 24).translated(area.getX(), area.getY()));
    line(g, p, c, area.getWidth() / 10);
}

struct Look final : LookAndFeel_V4
{
    int language = 0;
    Look()
    {
        setColour(PopupMenu::backgroundColourId, white);
        setColour(PopupMenu::textColourId, ink);
        setColour(PopupMenu::highlightedBackgroundColourId, wash(pink));
        setColour(PopupMenu::highlightedTextColourId, ink);
        setColour(ComboBox::textColourId, ink);
        setColour(ComboBox::outlineColourId, Colours::transparentBlack);
        setColour(TooltipWindow::backgroundColourId, ink);
        setColour(TooltipWindow::textColourId, white);
        setColour(TooltipWindow::outlineColourId, ink);
    }

    Font getComboBoxFont(ComboBox&) override { return font(16, true); }
    Font getPopupMenuFont() override { return font(16); }
    void positionComboBoxText(ComboBox& box, Label& l) override
    {
        l.setBounds(36,0,box.getWidth()-68,box.getHeight());
        l.setFont(getComboBoxFont(box));
        l.setJustificationType(Justification::centred);
    }
    void drawComboBox(Graphics& g, int w, int h, bool over, int, int, int, int, ComboBox& box) override
    {
        const bool hot = over || box.isMouseOver(true) || box.isPopupActive() || box.hasKeyboardFocus(true);
        auto b = box.getLocalBounds().toFloat().reduced(1.5f);
        plate(g,b,13,hot ? wash(purple,0.09f) : white,hot ? purple : rim,0);
        auto y = 0.5f*h;
        g.setColour(purple);
        g.drawEllipse(14,y-9,18,18,1.6f);
        g.drawEllipse(19,y-9,8,18,1.4f);
        g.drawLine(14,y,32,y,1.5f);
        icon(g, down, { (float)w-30,y-8,16,16 }, purple);
    }
    void drawPopupMenuBackground(Graphics& g,int w,int h) override
    {
        g.fillAll(white);
        g.setColour(rim);
        g.drawRect(0,0,w,h);
    }
    void drawPopupMenuItem(Graphics& g,const Rectangle<int>& area,bool separator,bool active,
                           bool highlight,bool ticked,bool,const String& name,const String&,
                           const Drawable*,const Colour*) override
    {
        auto b = area.toFloat().reduced(4,1);
        if (separator) { g.setColour(rim); g.fillRect(b.withHeight(1)); return; }
        if (highlight || ticked)
        {
            g.setColour(wash(highlight ? pink : purple,0.12f));
            g.fillRoundedRectangle(b,9);
        }
        if (ticked) star(g,b.getX()+16,b.getCentreY(),8,pink);
        label(g,name,b.withTrimmedLeft(33),16,active ? ink : muted,ticked,Justification::centredLeft);
    }
    void drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos,
                          float start, float end, Slider& s) override
    {
        const float cx = x + w * 0.5f, cy = y + h * 0.5f;
        const float half = 0.5f * (float) std::min(w,h);
        const bool marked = half >= 36;
        const float radius = half - (marked ? 9.0f : 5.0f);
        const auto c = s.findColour(Slider::rotarySliderFillColourId);
        const bool hot = s.isMouseOverOrDragging() || s.hasKeyboardFocus(false);
        const float angle = start + pos * (end - start);
        const float thickness = juce::jlimit(3.5f, 6.5f, radius * 0.15f);
        const auto at = [=](float a,float d) { return Point<float>(cx + d * std::sin(a), cy - d * std::cos(a)); };
        if (marked)
            for (int i=0; i<=10; ++i)
            {
                const float a = start + i * (end-start) / 10;
                const float d = i%5 == 0 ? 3.2f : 2.0f;
                g.setColour(wash(c,a <= angle ? 0.78f : 0.32f));
                g.fillEllipse(Box(d,d).withCentre(at(a,half-2.5f)));
            }
        Path rail, value;
        rail.addCentredArc(cx,cy,radius,radius,0,start,end,true);
        value.addCentredArc(cx,cy,radius,radius,0,start,angle,true);
        line(g,rail,wash(c,0.18f),thickness);
        if (pos > 0) line(g,value,hot ? solid(c) : c,thickness);
        // Follow the same mapping as the pointer, including logarithmic axes.
        if (s.isDoubleClickReturnEnabled())
        {
            const auto home = (float)s.valueToProportionOfLength(s.getDoubleClickReturnValue());
            if (home>=0 && home<=1 && std::abs(pos-home)>0.015f)
            {
                const float a = start+home*(end-start);
                g.setColour(ink);
                g.drawLine({at(a,radius-thickness*0.65f),at(a,radius+thickness*0.65f)},1.6f);
            }
        }
        const float r = radius - thickness * 1.17f;
        const Box body(cx-r, cy-r, r*2,r*2);
        g.setColour(ink.withAlpha(0.10f));
        g.fillEllipse(body.translated(0,2.0f));
        g.setGradientFill(ColourGradient(white,cx,cy-r*0.55f,wash(c,0.115f),cx,cy+r,false));
        g.fillEllipse(body);
        g.setColour(wash(c,hot ? 0.9f : 0.36f));
        g.drawEllipse(body,1.2f);
        Path pointer;
        pointer.startNewSubPath(at(angle,r*0.36f));
        pointer.lineTo(at(angle,r*0.83f));
        line(g,pointer,solid(c),juce::jlimit(2.6f,4.6f,r*0.16f));
        g.setColour(white);
        g.fillEllipse(Box(thickness*0.54f,thickness*0.54f).withCentre(at(angle,radius)));
    }
    void drawLinearSlider(Graphics& g, int x, int y, int w, int h, float value,
                          float, float, Slider::SliderStyle, Slider& s) override
    {
        const bool vertical = s.isVertical();
        const float cx = vertical ? x + 0.5f*w : value;
        const float cy = vertical ? value : y + 0.5f*h;
        auto c = s.findColour(Slider::trackColourId);
        g.setColour(wash(c,0.18f));
        if (vertical) g.fillRoundedRectangle(cx-3,(float)y,6,(float)h,3);
        else g.fillRoundedRectangle((float)x,cy-3,(float)w,6,3);
        const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
        const bool widthBand = vertical && s.getMinimum() == 0 && s.getMaximum() == 200;
        const bool hasReference = bipolar || widthBand;
        const float reference = s.getPositionOfValue(widthBand ? 100 : 0);
        g.setColour(c);
        if (vertical)
        {
            const float from = hasReference ? reference : (float)(y+h);
            g.fillRoundedRectangle(cx-3,std::min(from,cy),6,std::abs(from-cy),3);
            if (hasReference) g.fillRoundedRectangle(cx-10,reference-1,20,2,1);
        }
        else
        {
            const float from = bipolar ? reference : (float)x;
            g.fillRoundedRectangle(std::min(from,cx),cy-3,std::abs(cx-from),6,3);
            if (hasReference) g.fillRoundedRectangle(reference-1,cy-7,2,14,1);
        }
        const bool compact = vertical && s.getHeight() < 80;
        const auto thumb = Box(vertical ? 24.0f : 17.0f,vertical ? (compact ? 12.0f : 15.0f) : 17.0f).withCentre({cx,cy});
        if (s.isMouseOverOrDragging() || s.hasKeyboardFocus(false))
        {
            g.setColour(c.withAlpha(0.18f));
            g.fillRoundedRectangle(thumb.expanded(3),vertical ? 7.0f : 12.0f);
        }
        plate(g,thumb,vertical ? 4.5f : 8.5f,white,solid(c),1.5f);
        g.setColour(c);
        if (vertical) g.fillRoundedRectangle(cx-7,cy-1,14,2,1);
        else g.fillEllipse(cx-4,cy-4,8,8);
    }
};

inline int localeOf(const Component& c)
{
    if (auto* look = dynamic_cast<Look*>(&c.getLookAndFeel())) return look->language;
    return 0;
}

inline String tr(const Component& c,const String& text)
{
    return translate(localeOf(c),text);
}
}
