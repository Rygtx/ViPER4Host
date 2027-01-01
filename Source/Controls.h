#pragma once
#include "FilterPlot.h"

namespace viperhost::ui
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
    // A group of alternatives occupies one Tab stop. Arrow keys take the
    // same path as a click, so choosing a view never edits its parameters.
    void selectIn(OwnedArray<Action>& group,bool selected)
    {
        row = &group;
        setWantsKeyboardFocus(selected);
        setToggleState(selected,dontSendNotification);
    }
    bool keyPressed(const KeyPress& k) override
    {
        if (reset && k==KeyPress::homeKey && !k.getModifiers().isAnyModifierKeyDown())
        {
            reset();
            return true;
        }
        if (row && !k.getModifiers().isAnyModifierKeyDown()
            && (k==KeyPress::leftKey || k==KeyPress::rightKey))
        {
            const int direction = k==KeyPress::rightKey ? 1 : -1;
            for (int i=row->indexOf(this)+direction; isPositiveAndBelow(i,row->size()); i+=direction)
            {
                auto* next = (*row)[i];
                if (!next->isVisible() || !next->isEnabled()) continue;
                next->onClick();
                if (next->isShowing()) next->grabKeyboardFocus();
                break;
            }
            return true;
        }
        return Button::keyPressed(k);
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
    std::function<void()> reset;
    OwnedArray<Action>* row = nullptr;
};

inline String titleOf(Key k) { return String::fromUTF8(defs[k].label); }

inline String effectHelp(Key k)
{
    const auto key = "help." + String(defs[k].id);
    return translations(0).contains(key) ? key : String();
}

inline Action::Painter smallButton(Component& owner, String title, Colour colour)
{
    return [&owner,title,colour](Graphics& g, Box box, bool over, bool selected)
    {
        const auto fill = selected ? solid(colour) : wash(colour,over ? 0.18f : 0.09f);
        g.setColour(fill);
        g.fillRoundedRectangle(box.reduced(1),9);
        label(g,tr(owner,title),box,13.5f,selected ? white : accentText(colour),true);
    };
}

inline void setAvailable(Component& c, bool available)
{
    c.setEnabled(available);
    c.setAlpha(available ? 1.0f : 0.45f);
}

struct Switch final : Component
{
    Switch(State& state, Key k, Colour colour)
        : button(titleOf(k), [this,colour,k](Graphics& g, Box b, bool over, bool on)
        {
            if (k == bypass)
            {
                filledButton(g,b.reduced(2),14,on ? muted : dryRoute ? purple : pink,over);
                icon(g,power,{ 16, b.getCentreY()-10,20,20 },white);
                label(g,tr(*this,on ? "master.bypassed" : dryRoute ? "path.bypassOff" : "master.active"),
                      b.withTrimmedLeft(30),dryRoute && !on ? 14.5f : 16.0f,white,true);
                return;
            }
            if (b.getWidth() > 70)
            {
                label(g,tr(*this,titleOf(k)),b.withTrimmedRight(48),14,emphasised ? ink : muted,true);
                b = b.removeFromRight(47);
            }
            const auto fill = on ? (waiting ? Colour(0xffad5227) : colour) : Colour(0xffccc3d7);
            const bool compact = getWidth() > 70;
            const float h = compact ? 20.0f : 24.0f;
            const auto track = b.withSizeKeepingCentre(compact ? 35.0f : 43.0f,h);
            g.setColour(over ? fill.darker(0.10f) : emphasised ? fill : wash(fill,0.65f));
            g.fillRoundedRectangle(track,h*0.5f);
            const auto thumb = Box(h-6,h-6).withCentre({ on ? track.getRight()-h*0.5f : track.getX()+h*0.5f, b.getCentreY() });
            g.setColour(ink.withAlpha(0.13f));
            g.fillEllipse(thumb.translated(0,1.5f));
            g.setColour(white);
            g.fillEllipse(thumb);
            if (on && waiting) label(g,"!",thumb,16,fill,true);
            else if (on) star(g,thumb.getCentreX(),thumb.getCentreY(),compact ? 5.0f : 6.5f,solid(colour));
        })
    {
        button.setClickingTogglesState(true);
        button.setComponentID(defs[k].id);
        button.setTooltip(defs[k].name);
        button.reset = [&state,k]{ setValue(state,k,defs[k].initial); };
        addAndMakeVisible(button);
        attachment = std::make_unique<State::ButtonAttachment>(state, defs[k].id, button);
    }
    void resized() override { button.setBounds(getLocalBounds()); }
    void setEmphasised(bool used,String reason)
    {
        emphasised = used;
        inactiveHint = used ? String() : reason;
        button.repaint();
    }
    String inactiveHint;
    bool emphasised = true;
    bool dryRoute = false, waiting = false;
    Action button;
    std::unique_ptr<State::ButtonAttachment> attachment;
};

struct Control final : Component, private AsyncUpdater
{
    enum Type { rotary, vertical, horizontal, compact };
    static Type typeFor(Key k)
    {
        if ((k>=split3a && k<=split5d) || (k>=lowWidth && k<=highWidth) || k==imageLow || k==imageHigh
            || k==bassFreq || k==bassGain || k==monoFreq || k==monoGain || k==psyCut || k==psyIntensity
            || k==spectrumFreq || k==exciter || k==tubeDrive || k==tubeMix || k==widen || k==depth
            || (k>=filterFreq && k<=filterRelease) || (k>=dyn2Freq && k<=dyn10Release))
            return compact;
        if (k == sideLow || k == sideHigh
            || (k >= lowThreshold && k <= highThreshold) || k == lowMidThreshold || k == highMidThreshold || k == fetThreshold)
            return vertical;
        if (k == psyOriginal || k == irCross || k == wet || k == reverbDry
            || k == mix || k == output || k == pan || k == leftGain || k == rightGain)
            return horizontal;
        return rotary;
    }

    Control(State& state, Key k, Colour c) : key(k), type(typeFor(k)), slider(k), colour(c)
    {
        auto& d = defs[key];
        slider.setName(titleOf(k));
        slider.setComponentID(d.id);
        slider.compact = type==compact;
        slider.typeValue = [this]{ number.showEditor(); };
        slider.setSliderStyle(type == compact ? Slider::RotaryVerticalDrag
                              : type == rotary ? Slider::RotaryHorizontalVerticalDrag
                              : type == vertical ? Slider::LinearVertical : Slider::LinearHorizontal);
        slider.setTextBoxStyle(Slider::NoTextBox,false,0,0);
        slider.setMouseDragSensitivity(170);
        slider.setRotaryParameters(3.84f,8.725f,true);
        slider.setColour(Slider::rotarySliderFillColourId, c);
        slider.setColour(Slider::trackColourId, c);
        slider.setMouseCursor(type == horizontal ? MouseCursor::LeftRightResizeCursor : MouseCursor::UpDownResizeCursor);
        addAndMakeVisible(slider);
        attachment = std::make_unique<State::SliderAttachment>(state,d.id,slider);
        number.setColour(Label::textColourId,normalText());
        number.setColour(Label::textWhenEditingColourId,ink);
        number.setColour(Label::backgroundWhenEditingColourId,wash(c));
        number.setColour(Label::outlineWhenEditingColourId,c);
        number.setColour(TextEditor::textColourId,ink);
        number.setColour(TextEditor::backgroundColourId,white);
        number.setColour(TextEditor::highlightColourId,accentText(c));
        number.setColour(TextEditor::highlightedTextColourId,white);
        number.setJustificationType(Justification::centred);
        number.setRepaintsOnMouseActivity(true);
        number.setBorderSize(BorderSize<int>(0));
        number.setFont(font(type == rotary ? 16.5f : 15.0f,true));
        number.setMouseCursor(MouseCursor::UpDownResizeCursor);
        number.setComponentID(String(d.id)+"Value");
        // Restore the current automated value even if the edit was cancelled or unchanged.
        number.onEditorHide = [this]{ triggerAsyncUpdate(); };
        number.onTextChange = [this,&state]
        {
            if (const auto value = number.parse(number.getText()); value && isEnabled())
            {
                const auto v = *value;
                if (key==leftGain || key==rightGain)
                {
                    Slider::ScopedDragNotification gesture(slider);
                    slider.setValue(v,sendNotificationSync);
                }
                else setValue(state,key,v);
            }
            refresh();
        };
        addAndMakeVisible(number);
        slider.onValueChange = [this]{ refresh(); };
        translateControl();
        if (key == bassFreq || key == monoFreq)
        {
            mode = std::make_unique<ParameterAttachment>(*state.getParameter(defs[key == bassFreq ? bassMode : monoMode].id),
                [this](float v)
                {
                    const bool adjustable = v < 1.5f;
                    if (!adjustable) number.hideEditor(true);
                    setEnabled(adjustable);
                    slider.setAlpha(adjustable ? 1.0f : 0.40f);
                    translateControl();
                });
        }
        if (dynamicField(key,filterQ))
        {
            mode = std::make_unique<ParameterAttachment>(*state.getParameter(defs[key-2].id),
                [this,param=state.getParameter(d.id)](float shape)
                {
                    // Limit only the displayed slope. Switching back restores the host's peak Q.
                    slider.setRange(defs[filterQ].min,maxFilterQ(roundToInt(shape)),0.1);
                    slider.setValue(param->convertFrom0to1(param->getValue()),dontSendNotification);
                    translateControl();
                });
        }
        if (mode) mode->sendInitialUpdate();
    }
    void handleAsyncUpdate() override { refresh(); }
    void finishEdit()
    {
        number.drag.end();
        slider.preciseDrag.end();
        number.hideEditor(true);
    }
    void visibilityChanged() override { if (!isVisible()) finishEdit(); }
    Colour normalText() const { return type==compact || type==horizontal ? accentText(colour) : ink; }
    void setEmphasised(bool used,String reason={})
    {
        // These values can be edited in advance even while the mode ignores them.
        inactiveHint = used ? String() : reason;
        slider.setAlpha(used ? 1.0f : 0.46f);
        number.setColour(Label::textColourId,used ? normalText() : muted);
    }
    void resized() override
    {
        if (type == horizontal)
        {
            slider.setBounds(0,22,getWidth(),getHeight()-22);
            const int fieldWidth = std::min(82,getWidth()/2);
            number.setBounds(getWidth()-fieldWidth-7,0,fieldWidth,22);
        }
        else if (type == compact)
        {
            slider.setBounds(2,0,getWidth()-4,getHeight()-23);
            number.setBounds(4,getHeight()-23,getWidth()-8,23);
        }
        else
        {
            slider.setBounds(0,0,getWidth(),getHeight()-42);
            number.setBounds(0,getHeight()-42,getWidth(),23);
        }
    }
    String displayName() const
    {
        if (key==ceiling) return tr(*this,"param.ceiling");
        if (key==clarityGain) return tr(*this,"param.amount");
        if (dynamicField(key,filterQ) && slider.getMaximum() < defs[key].max) return tr(*this,"param.slope");
        const auto title = tr(*this,titleOf(key));
        return axis.isEmpty() ? title : axis+"  "+title;
    }
    void refresh()
    {
        const auto v = (float)slider.editValue();
        String value = defs[key].format(v);
        if (key == diffLP && v == 0) value = tr(*this,"state.off");
        if ((key == bassFreq || key == monoFreq) && !isEnabled()) value = tr(*this,"param.fixed");
        if (key == pan && v != 0) value = String(v<0 ? "L " : "R ") + String(std::abs(v),0) + "%";
        if (!number.isBeingEdited()) number.setText(value,dontSendNotification);
        repaint();
    }
    void translateControl()
    {
        const auto name = displayName();
        slider.setTitle(name);
        const auto range = defs[key].format((float)slider.limitEdit(slider.getMinimum())) + " – "
                         + defs[key].format((float)slider.limitEdit(slider.getMaximum()));
        editHint = name+"   ·   "+tr(*this,"input.range")+"  "+range+"   ·   "+tr(*this,"input.reset")
                 +"  "+defs[key].format((float)slider.limitEdit(defs[key].initial));
        const auto help = isEnabled() ? name + "   " + range + "\n" + tr(*this,"hint.reset")
                                        + "   " + defs[key].format((float)slider.limitEdit(defs[key].initial))
                                      : tr(*this,"param.fixed");
        slider.setTooltip(help);
        number.setTitle(name);
        number.setTooltip(name + "   " + range + "\n" + tr(*this,"hint.editValue"));
        refresh();
    }
    void paint(Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        auto name = displayName();
        const bool hot = number.isMouseOver() || number.hasKeyboardFocus(false);
        if (isEnabled() && !number.isBeingEdited())
        {
            auto field = number.getBounds().toFloat().reduced(0.5f);
            if (type != horizontal && type != compact)
                field = field.withSizeKeepingCentre(std::min(88.0f,field.getWidth()),field.getHeight());
            g.setColour(wash(colour,hot ? 0.17f : 0.075f));
            g.fillRoundedRectangle(field,6);
            if (hot)
            {
                g.setColour(colour);
                g.drawRoundedRectangle(field,6,1);
            }
        }
        if (type == horizontal)
            label(g,name,{7,0,(float)number.getX()-8,22},getWidth() < 200 ? 13.5f : 15.0f,ink,true,Justification::centredLeft);
        else if (type==compact)
            label(g,name,slider.getBounds().toFloat(),13.5f,isEnabled() ? ink : muted,true);
        else
            label(g,name,b.removeFromBottom(20),14.5f,muted,true);
    }

    String axis, inactiveHint, editHint;
    Key key;
    Type type;
    ParameterSlider slider;
    Colour colour;
    std::unique_ptr<State::SliderAttachment> attachment;
    std::unique_ptr<ParameterAttachment> mode;
    ValueLabel number {slider};
};

struct Choices final : Component
{
    Choices(State& state, Key key, Colour accent, bool large)
        : defaultIndex(roundToInt(defs[key].initial-defs[key].min)),
          colour(accent), tall(large), compactBass(key==bassMode || key==monoMode),
          attachment(*state.getParameter(defs[key].id), [this,key](float v)
          {
              const int selected = roundToInt(v) - (key == psyOrder ? 2 : 0);
              for (int i=0; i<items.size(); ++i)
                  items[i]->selectIn(items,i==selected);
          })
    {
        auto names = StringArray::fromTokens(defs[key].items, "|", "");
        if (key == psyOrder) names = StringArray { "2", "3", "4", "5" };
        if (key == curePreset) names = StringArray { "650 Hz / 9.5 dB", "700 Hz / 6.0 dB", "700 Hz / 4.5 dB" };
        if (key == diffSide) names = StringArray { "choice.delayRight","choice.delayLeft" };
        if (dynamicField(key,filterType)) names = StringArray { "choice.peak","choice.lowShelf","choice.highShelf" };
        if (key == analogMode) names = StringArray { "choice.light","choice.classic","choice.deep" };
        if (key == bassMode || key == monoMode) names = StringArray { "choice.natural","Pure Bass+","choice.subwoofer" };
        if (key == lufsSpeed) names = StringArray { "choice.slow","choice.normal","choice.fast" };
        if (key == clarityMode) names.set(0,"choice.natural");
        const int offset = key == psyOrder ? 2 : 0;
        for (int i = 0; i < names.size(); ++i)
        {
            auto* button = items.add(new Action(names[i], [this,key,i,name=names[i]](Graphics& g, Box b, bool over, bool active)
            {
                auto box = b.reduced(2);
                if (active || over)
                    plate(g,box,tall ? 14.0f : 11.0f,active ? white : wash(colour,0.045f),
                          wash(colour,active ? 0.36f : 0.14f),active ? 1.5f : 0);
                const auto text = active ? accentText(colour) : over ? ink : muted;
                if (key == curePreset)
                {
                    label(g,name.upToFirstOccurrenceOf(" / ",false,false),box.withTrimmedBottom(39),17,text,true);
                    label(g,name.fromFirstOccurrenceOf(" / ",false,false),box.withTrimmedTop(36),15,text,active);
                    return;
                }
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
                label(g,tr(*this,name),box,textSize(),text,active);
            }));
            button->setToggleable(true);
            button->onClick = [this,i,offset]{ attachment.setValueAsCompleteGesture((float)(i+offset)); };
            button->reset = [this,key]
            {
                attachment.setValueAsCompleteGesture(defs[key].initial);
                auto* selected = items[defaultIndex];
                if (selected->isShowing()) selected->grabKeyboardFocus();
            };
            button->setComponentID(String(defs[key].id) + (key == psyOrder && i == 0 ? String() : String(i)));
            addAndMakeVisible(button);
        }
        attachment.sendInitialUpdate();
    }
    void translateControls()
    {
        const String hint = tr(*this,"hint.optionReset")+"  "+tr(*this,items[defaultIndex]->getName());
        for (auto* item : items)
        {
            item->setTitle(tr(*this,item->getName()));
            item->setTooltip(hint);
        }
    }
    float textSize() const { return compactBass ? 13.0f : 14.5f; }
    void resized() override
    {
        auto b = getLocalBounds().reduced(2);
        if (compactBass)
        {
            // Leave the same padding around each translated mode name.
            const auto face = font(textSize(),true);
            auto width = [&](int i) { return (int)std::ceil(GlyphArrangement::getStringWidth(face,items[i]->getTitle())); };
            const int spare = b.getWidth()-width(0)-width(1)-width(2);
            items[0]->setBounds(b.removeFromLeft(width(0)+spare/3));
            items[1]->setBounds(b.removeFromLeft(width(1)+(spare-spare/3)/2));
            items[2]->setBounds(b);
            return;
        }
        for (int i = 0; i < items.size(); ++i)
            items[i]->setBounds(b.removeFromLeft(b.getWidth() / (items.size()-i)));
    }
    void paint(Graphics& g) override
    {
        g.setColour(wash(colour,0.09f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), tall ? 17.0f : 13.0f);
    }
    const int defaultIndex;
    Colour colour;
    bool tall;
    const bool compactBass;
    OwnedArray<Action> items;
    ParameterAttachment attachment;
};

struct Card : Component
{
    Card(State& state, Key enable, Icon glyph, Colour c, std::initializer_list<Key> knobs,
         Key mode = numKeys, String note = {})
        : key(enable), symbol(glyph), colour(c), caption(note)
    {
        if (key != ceiling)
        {
            toggle = std::make_unique<Switch>(state,key,c);
            toggle->button.onClick = [this]{ repaint(); };
            addAndMakeVisible(*toggle);
        }
        for (auto k : knobs)
        {
            auto* value = controls.add(new Control(state,k,c));
            addAndMakeVisible(value);
        }
        if (key == systemOn)
        {
            headerLimit = 282;
            auto update = [this]
            {
                auto& x = control(xLow);
                x.refresh();
                for (auto* item : controls)
                    if (item->key!=strength && item->key!=xLow)
                        item->setEmphasised(x.slider.getValue()>120,"hint.xLowLimit");
                repaint();
            };
            control(xLow).slider.onValueChange = update;
            update();
        }
        if (key == bassOn || key == monoOn)
        {
            ramp = std::make_unique<Switch>(state,key == bassOn ? bassAntiPop : monoAntiPop,c);
            addAndMakeVisible(*ramp);
        }
        if (mode != numKeys)
        {
            choices = std::make_unique<Choices>(state,mode,c,key == analogOn || key == cureOn);
            addAndMakeVisible(*choices);
        }
    }
    Control& control(Key id) const
    {
        return **std::find_if(controls.begin(),controls.end(),[id](auto* value){ return value->key == id; });
    }
    virtual void translateControls()
    {
        if (toggle)
        {
            toggle->button.setTitle(tr(*this,titleOf(key)));
            const auto help = tr(*this,effectHelp(key));
            toggle->button.setTooltip(toggle->button.getTitle() + (help.isEmpty() ? String() : "\n" + help));
        }
        if (choices)
        {
            choices->translateControls();
            if (choices->compactBass) choices->resized();
        }
        if (ramp)
        {
            ramp->button.setTitle(tr(*this,"param.antiPop"));
            ramp->button.setTooltip(tr(*this,"hint.antiPop"));
        }
        for (auto* value : controls) value->translateControl();
    }
    bool compactBass() const { return key==bassOn || key==monoOn || key==psyOn; }
    void visibilityChanged() override
    {
        if (!isVisible()) finishAllEdits();
    }
    void finishAllEdits()
    {
        for (auto* c : controls) c->finishEdit();
        finishEdit();
    }
    virtual void finishEdit() {}
    // A switched-on card may still pass audio through. Share the reason
    // between the overview, the card and context-sensitive help.
    virtual String inactiveReason() const { return {}; }
    float titleSize() const { return compactBass() ? 16.5f : 18.5f; }
    int titleLeft() const { return compactBass() ? 15 : 62; }
    int titleRight() const
    {
        return headerLimit > 0 ? headerLimit : toggle ? toggle->getX()-5 : getWidth()-110;
    }
    void resized() override
    {
        if (toggle) toggle->setBounds(getWidth()-(compactBass() ? 59 : 67),11,52,35);
        if (choices)
        {
            if (key == vheOn) choices->setBounds(50,91,getWidth()-100,58);
            else if (key == cureOn) choices->setBounds(50,57,getWidth()-100,100);
            else if (controls.isEmpty()) choices->setBounds(20,88,getWidth()-40,110);
            else choices->setBounds(20,getHeight()-55,getWidth()-40,36);
        }
        if (key == reverbOn)
        {
            const int bottomRow = getHeight()-65;
            for (int i=0; i<3; ++i)
                controls[i]->setBounds(12+i*335/3,53,(i+1)*335/3-i*335/3,bottomRow-59);
            controls[3]->setBounds(12,bottomRow,164,50);
            controls[4]->setBounds(181,bottomRow,164,50);
            return;
        }
        if (key == channelOn)
        {
            for (int i=0; i<controls.size(); ++i)
                controls[i]->setBounds(20,55+i*57,getWidth()-40,51);
            return;
        }
        auto area = getLocalBounds().reduced(12,0);
        area.removeFromTop(56);
        area.removeFromBottom(choices ? 60 : 20);
        const int h = std::min(area.getHeight(), 150);
        const int w = std::min(area.getWidth(),145*controls.size());
        auto row = area.withSizeKeepingCentre(w,h);
        for (int i = 0; i < controls.size(); ++i)
            controls[i]->setBounds(row.removeFromLeft(row.getWidth()/(controls.size()-i)));
    }
    void paintSurface(Graphics& g, Box b) const
    {
        const bool active = !toggle || toggle->button.getToggleState();
        plate(g,b,19,white,active ? wash(colour,0.62f) : rim);
        if (active && toggle)
        {
            g.setColour(solid(colour));
            g.fillRoundedRectangle(b.getX(),b.getY()+19,3.5f,21,1.75f);
        }
        if (compactBass()) return;
        const Box badge(18,12,34,34);
        g.setColour(active ? solid(colour) : wash(colour));
        g.fillRoundedRectangle(badge,11);
        icon(g,symbol,badge.reduced(6),active ? white : solid(colour));
    }
    void paint(Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        paintSurface(g,b.reduced(1).withTrimmedBottom(3));
        auto title = tr(*this,titleOf(key));
        const float limit = (float)titleRight();
        label(g,title,{(float)titleLeft(),10,limit-titleLeft()-4,38},titleSize(),ink,true,Justification::centredLeft);
        if (key == systemOn && control(xLow).slider.getValue()<=120)
            label(g,tr(*this,"hint.xLowLimit"),{288,11,359,36},13,muted,false,Justification::centredRight);
        if (key == psyOn) label(g,tr(*this,"param.order"),{10,215,58,36},14,muted,true);
        if (key == vheOn) label(g,tr(*this,"param.surroundLevel"),{16,56,b.getWidth()-32,28},15,muted,true);
        if (key == speakerOn)
            label(g,tr(*this,caption),{62,43,b.getWidth()-85,32},14,muted,false,Justification::centredLeft);
        else if (caption.isNotEmpty())
            label(g,tr(*this,caption),{10,b.getHeight()-56,b.getWidth()-20,34},14,muted);
    }
    Key key;
    Icon symbol;
    Colour colour;
    String caption;
    std::unique_ptr<Switch> toggle;
    std::unique_ptr<Choices> choices;
    OwnedArray<Control> controls;
    std::unique_ptr<Switch> ramp;
    int headerLimit = 0;
};
}
