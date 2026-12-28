#pragma once
#include "Parameters.h"
#include "Style.h"

namespace sakura::ui
{
using namespace style;

struct Action final : Button
{
    using Painter = std::function<void(Graphics&, Box, bool, bool)>;
    Action(String title, Painter fn) : Button(title), draw(std::move(fn))
    {
        setTitle(title);
        setMouseCursor(MouseCursor::PointingHandCursor);
    }
    void paintButton(Graphics& g, bool over, bool pressed) override
    {
        const auto b = getLocalBounds().toFloat();
        draw(g, b.translated(0, pressed ? 1.0f : 0.0f), over, getToggleState());
        if (hasKeyboardFocus(false))
        {
            g.setColour(purple);
            g.drawRoundedRectangle(b.reduced(2), 10, 1.5f);
        }
    }
    Painter draw;
};

inline String titleOf(Key k) { return String::fromUTF8(defs[k].label); }

struct Switch final : Component
{
    Switch(State& state, Key k, Colour colour)
        : button(titleOf(k), [colour,k](Graphics& g, Box b, bool over, bool on)
        {
            if (k == bypass)
            {
                const auto fill = on ? muted : pink;
                plate(g,b.reduced(2),19,over ? fill.brighter(0.08f) : fill,fill,2);
                icon(g,power,{ 16, b.getCentreY()-10,20,20 },white);
                label(g,on ? u8"已旁路" : u8"效果开启", b.withTrimmedLeft(26),16,white,true);
                return;
            }
            const auto fill = on ? colour : Colour(0xffded6e4);
            const auto track = b.withSizeKeepingCentre(43,24);
            g.setColour(over ? fill.darker(0.08f) : fill);
            g.fillRoundedRectangle(track,12);
            const auto thumb = Box(18,18).withCentre({ b.getCentreX()+(on ? 9.5f : -9.5f), b.getCentreY() });
            g.setColour(ink.withAlpha(0.13f));
            g.fillEllipse(thumb.translated(0,1.5f));
            g.setColour(white);
            g.fillEllipse(thumb);
            if (on) flower(g,thumb.getCentreX(),thumb.getCentreY(),6.0f,colour);
        })
    {
        button.setClickingTogglesState(true);
        button.setComponentID(defs[k].id);
        button.setTooltip(k == bypass ? String(u8"切换原声与效果") : String(u8"开关") + titleOf(k));
        addAndMakeVisible(button);
        attachment = std::make_unique<State::ButtonAttachment>(state, defs[k].id, button);
    }
    void resized() override { button.setBounds(getLocalBounds()); }
    Action button;
    std::unique_ptr<State::ButtonAttachment> attachment;
};

struct Control final : Component
{
    enum Type { rotary, vertical, horizontal };
    Control(State& state, Key k, Colour c, Type t = rotary) : key(k), colour(c), type(t)
    {
        auto& d = defs[key];
        slider.setName(titleOf(k));
        slider.setComponentID(d.id);
        slider.setTitle(d.name);
        slider.setSliderStyle(type == rotary ? Slider::RotaryHorizontalVerticalDrag
                              : type == vertical ? Slider::LinearVertical : Slider::LinearHorizontal);
        slider.setTextBoxStyle(Slider::NoTextBox,false,0,0);
        slider.setMouseDragSensitivity(170);
        slider.setRotaryParameters(3.84f,8.725f,true);
        slider.setColour(Slider::rotarySliderFillColourId, colour);
        slider.setColour(Slider::trackColourId, colour);
        slider.setTooltip(String(d.name) + String(u8"   ·   双击复位"));
        slider.setMouseCursor(type == horizontal ? MouseCursor::LeftRightResizeCursor : MouseCursor::UpDownResizeCursor);
        addAndMakeVisible(slider);
        attachment = std::make_unique<State::SliderAttachment>(state,d.id,slider);
        slider.onValueChange = [this]{ repaint(); };
        if (key == bassFreq)
        {
            mode = std::make_unique<ParameterAttachment>(*state.getParameter(defs[bassMode].id),
                [this](float v)
                {
                    const bool adjustable = v < 0.5f;
                    setEnabled(adjustable);
                    setAlpha(adjustable ? 1.0f : 0.48f);
                    repaint();
                });
            mode->sendInitialUpdate();
        }
    }
    void resized() override
    {
        if (type == horizontal) slider.setBounds(0,22,getWidth(),getHeight()-22);
        else slider.setBounds(0,0,getWidth(),getHeight()-40);
    }
    void paint(Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        const auto name = titleOf(key);
        const auto v = (float) slider.getValue();
        String value = defs[key].format(v);
        if (key == diffLP && v == 0) value = u8"关闭";
        if (key == bassFreq && !isEnabled()) value = u8"固定频点";
        if (type == horizontal)
        {
            auto head = b.removeFromTop(23).reduced(7,0);
            label(g,name,head,15,ink,true,Justification::centredLeft);
            label(g,value,head,15,colour.darker(0.2f),true,Justification::centredRight);
            return;
        }
        if (type == vertical) value = String(v,1);
        label(g,name,b.removeFromBottom(20),14.5f,muted,true);
        label(g,value,b.removeFromBottom(23),type == vertical ? 15 : 16.5f,ink,true);
    }

    Key key;
    Colour colour;
    Type type;
    Slider slider;
    std::unique_ptr<State::SliderAttachment> attachment;
    std::unique_ptr<ParameterAttachment> mode;
};

struct Choices final : Component
{
    Choices(State& state, Key key, Colour accent, bool large)
        : colour(accent), tall(large),
          attachment(*state.getParameter(defs[key].id), [this](float v) { selected = roundToInt(v); repaint(); })
    {
        const auto names = StringArray::fromTokens(defs[key].items, "|", "");
        for (int i = 0; i < names.size(); ++i)
        {
            auto* button = items.add(new Action(names[i], [this,i,name=names[i]](Graphics& g, Box b, bool over, bool)
            {
                const bool active = i == selected;
                auto box = b.reduced(2);
                if (active || over)
                    plate(g,box,tall ? 14.0f : 11.0f,active ? white : wash(colour,0.045f),
                          wash(colour,active ? 0.36f : 0.14f),active ? 1.5f : 0);
                const auto text = active ? colour.darker(0.22f) : muted;
                if (tall)
                {
                    const float cx = b.getCentreX();
                    for (int j = -2; j <= 2; ++j)
                    {
                        const auto a = (float)(3-std::abs(j)) * (4.0f + 2.5f*i);
                        g.setColour(active ? colour : wash(muted,0.55f));
                        g.fillRoundedRectangle(cx + j*8 - 2, b.getCentreY()-12-a,4,2*a,2);
                    }
                    box = box.removeFromBottom(34);
                }
                label(g,name,box,14.5f,text,active);
            }));
            button->onClick = [this,i]{ attachment.setValueAsCompleteGesture((float)i); };
            button->setComponentID(String(defs[key].id) + String(i));
            addAndMakeVisible(button);
        }
        attachment.sendInitialUpdate();
    }
    void resized() override
    {
        auto b = getLocalBounds().reduced(2);
        for (int i = 0; i < items.size(); ++i)
            items[i]->setBounds(b.removeFromLeft(b.getWidth() / (items.size()-i)));
    }
    void paint(Graphics& g) override
    {
        g.setColour(wash(colour,0.085f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), tall ? 17.0f : 13.0f);
    }
    Colour colour;
    bool tall;
    int selected = 0;
    OwnedArray<Action> items;
    ParameterAttachment attachment;
};

struct Card final : Component
{
    Card(State& state, Key enable, Icon glyph, Colour c, std::initializer_list<Key> knobs,
         Key mode = numKeys, String note = {})
        : key(enable), symbol(glyph), colour(c), caption(note)
    {
        if (key != ceiling)
        {
            toggle = std::make_unique<Switch>(state,key,c);
            addAndMakeVisible(*toggle);
        }
        for (auto k : knobs)
        {
            auto* value = controls.add(new Control(state,k,c,key == eqOn ? Control::vertical : Control::rotary));
            addAndMakeVisible(value);
        }
        if (mode != numKeys)
        {
            choices = std::make_unique<Choices>(state,mode,c,controls.isEmpty());
            addAndMakeVisible(*choices);
        }
    }
    void resized() override
    {
        if (toggle) toggle->setBounds(getWidth()-67,11,52,35);
        if (choices)
        {
            if (controls.isEmpty()) choices->setBounds(20,80,getWidth()-40,98);
            else if (key == dynamicEqOn) choices->setBounds(getWidth()-375,12,290,34);
            else choices->setBounds(20,getHeight()-55,getWidth()-40,36);
        }
        const bool wide = key == eqOn || key == dynamicEqOn;
        auto area = getLocalBounds().reduced(wide ? 23 : 12,0);
        area.removeFromTop(56);
        area.removeFromBottom(choices && !wide ? 60 : 20);
        const int h = std::min(area.getHeight(), key == eqOn ? 169 : 150);
        const int w = std::min(area.getWidth(),145*controls.size());
        auto row = area.withSizeKeepingCentre(w,h);
        for (int i = 0; i < controls.size(); ++i)
            controls[i]->setBounds(row.removeFromLeft(row.getWidth()/(controls.size()-i)));
    }
    void paint(Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        plate(g,b.reduced(1).withTrimmedBottom(3),21);
        g.setColour(wash(colour));
        g.fillRoundedRectangle(18,12,34,34,12);
        icon(g,symbol,{24,18,22,22},colour.darker(0.05f));
        auto title = titleOf(key);
        auto titleFont = font(18.5f,true);
        float size = GlyphArrangement::getStringWidth(titleFont,title);
        label(g,title,{62,10,size+3,38},18.5f,ink,true,Justification::centredLeft);
        const float titleEnd = size + 74;
        label(g,defs[key].name,{titleEnd,11,b.getWidth()-titleEnd-70,38},13.5f,muted,false,Justification::centredLeft);
        if (key == eqOn)
        {
            g.setColour(wash(colour,0.22f));
            g.drawHorizontalLine(120,23,b.getWidth()-23);
            label(g,u8"±12 dB", {b.getWidth()-158,12,70,34},14,muted,true);
        }
        if (key == speakerOn)
        {
            for (float x : { b.getCentreX()-42, b.getCentreX()+42 })
            {
                icon(g,speaker,{ x-37,80,74,74 },colour);
                g.setColour(wash(colour,0.32f));
                g.fillEllipse(x-9,116,18,18);
            }
            star(g, b.getCentreX(),97,9,peach);
            star(g, b.getCentreX()+91,130,7,colour);
            star(g, b.getCentreX()-94,109,8,purple);
        }
        if (key == ceiling)
        {
            g.setColour(wash(colour));
            g.fillRoundedRectangle(b.getRight()-76,16,58,25,12);
            label(g,u8"常开",{b.getRight()-76,16,58,25},14,colour.darker(0.2f),true);
        }
        if (caption.isNotEmpty())
            label(g,caption,{10,b.getHeight()-56,b.getWidth()-20,34},14,muted);
    }
    Key key;
    Icon symbol;
    Colour colour;
    String caption;
    std::unique_ptr<Switch> toggle;
    std::unique_ptr<Choices> choices;
    OwnedArray<Control> controls;
};
}
