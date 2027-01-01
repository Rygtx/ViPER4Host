#pragma once
#include "GraphicPlot.h"

namespace viperhost::ui
{
// Selecting a band is local to this editor. Only the number of active bands
// belongs to the host, and changing it never rewrites a band's settings.
struct BandPicker final : Component
{
    BandPicker(int maximum, Colour c, std::function<void(int)> fn) : change(std::move(fn))
    {
        for (int i=0; i<maximum; ++i)
        {
            auto* button = items.add(new Action(String(i+1),[this,i,c](Graphics& g,Box b,bool over,bool active)
            {
                if (active)
                    filledButton(g,b.reduced(2),9,c,over);
                else
                {
                    g.setColour(wash(c,over ? 0.20f : 0.08f));
                    g.fillRoundedRectangle(b.reduced(2),9);
                }
                const auto text = describe ? describe(i) : String(i+1);
                label(g,text,b.reduced(3,0),14,active ? white : ink,true);
                if (isOn && isOn(i))
                {
                    g.setColour(active ? white : c);
                    g.fillEllipse(b.getRight()-12,6,6,6);
                }
            }));
            button->setComponentID((maximum == 10 ? "editDynamic" : "editCompressor") + String(i+1));
            button->setToggleable(true);
            button->onClick = [this,i] { select(i); };
            addChildComponent(button);
        }
    }
    void select(int index)
    {
        selected = jlimit(0,count-1,index);
        for (int i=0; i<items.size(); ++i)
        {
            items[i]->setVisible(i<count);
            items[i]->selectIn(items,i==selected);
        }
        resized();
        change(selected);
        repaint();
    }
    void setCount(int n) { count = n; select(selected); }
    void resized() override
    {
        int w = std::min(maxWidth,getWidth()/count);
        for (int i=0; i<count; ++i) items[i]->setBounds(w*i,0,w,getHeight());
    }
    int selected = 0, count = 1, maxWidth = 49;
    OwnedArray<Action> items;
    std::function<void(int)> change;
    std::function<String(int)> describe;
    std::function<bool(int)> isOn;
};

// Zoom affects only editor layout. Keep both processors and their controls
// alive so switching views preserves automation and the selected band.
struct PlotCard : Card
{
    PlotCard(State& s,Key k,Icon glyph,Colour c,Key mode)
        : Card(s,k,glyph,c,{},mode),
          zoom("eq.expand",[c](Graphics& g,Box b,bool over,bool enlarged)
          {
              g.setColour(wash(c,over || enlarged ? 0.18f : 0.08f));
              g.fillRoundedRectangle(b.reduced(1),9);
              const auto m = b.getCentre();
              Path corners;
              for (int x : {-1,1})
                  for (int y : {-1,1})
                  {
                      const float a = enlarged ? 2.0f : 8.0f, z = 10-a;
                      corners.startNewSubPath(m.x+x*z,m.y+y*a);
                      corners.lineTo(m.x+x*a,m.y+y*a);
                      corners.lineTo(m.x+x*a,m.y+y*z);
                  }
              line(g,corners,accentText(c),1.8f);
          })
    {
        headerLimit = k==eqOn ? 230 : 183;
        zoom.setComponentID(k==eqOn ? "zoomGraphic" : "zoomDynamic");
        zoom.setClickingTogglesState(true);
        zoom.setBounds(headerLimit+4,10,38,34);
        addAndMakeVisible(zoom);
    }
    void translateControls() override
    {
        Card::translateControls();
        updateZoomTitle();
    }
    void updateZoomTitle()
    {
        const auto title = tr(*this,zoom.getToggleState() ? "eq.collapse" : "eq.expand");
        zoom.setTitle(title);
        zoom.setTooltip(title);
    }
    Action zoom;
};

struct GraphicCard final : PlotCard
{
    explicit GraphicCard(State& state)
        : PlotCard(state,eqOn,equaliser,pink,eqBands), graph(state),
          prev("eq.previousBand",arrow(style::previous)), nextBand("eq.nextBand",arrow(style::next)),
          flat("eq.flatten",smallButton(*this,"eq.flatten",colour)),
          undo("action.undo",smallButton(*this,"action.undo",purple)),
          redo("action.redo",smallButton(*this,"action.redo",purple)),
          bank(*state.getParameter(defs[eqBands].id),[this](float v)
          {
              number.hideEditor(true);
              graph.setBank(roundToInt(v));
          })
    {
        addAndMakeVisible(graph);
        addAndMakeVisible(number);
        for (auto* item : {&prev,&nextBand,&undo,&redo,&flat}) addAndMakeVisible(item);
        number.setComponentID("graphicValue");
        number.setFont(font(15,true));
        number.setColour(Label::textColourId,accentText(colour));
        number.setColour(Label::textWhenEditingColourId,ink);
        number.setColour(Label::backgroundWhenEditingColourId,white);
        number.setColour(Label::outlineWhenEditingColourId,colour);
        number.setJustificationType(Justification::centred);
        number.setMouseCursor(MouseCursor::UpDownResizeCursor);
        number.onEditorShow = [this]{ typing = graph.selected; };
        number.onTextChange = [this]
        {
            const auto db = parseValue(graph.keyAt(graph.selected),number.getText(),InputRange::reject);
            if (db) graph.setGain(*db);
            refresh();
        };
        number.onEditorHide = [this]
        {
            MessageManager::callAsync([safe=SafePointer<GraphicCard>(this)]{ if (safe) safe->refresh(); });
        };
        graph.onChange = [this]{ if (typing!=graph.selected) number.hideEditor(true); refresh(); };
        graph.onType = [this]{ number.showEditor(); };
        prev.setComponentID("graphicPrev");
        nextBand.setComponentID("graphicNext");
        undo.setComponentID("graphicUndo");
        redo.setComponentID("graphicRedo");
        flat.setComponentID("graphicFlat");
        prev.onClick = [this]{ graph.select(graph.selected-1); };
        nextBand.onClick = [this]{ graph.select(graph.selected+1); };
        flat.onClick = [this]{ graph.flatten(); };
        undo.onClick = [this]{ graph.stepHistory(false); };
        redo.onClick = [this]{ graph.stepHistory(true); };
        bank.sendInitialUpdate();
    }

    Action::Painter arrow(Icon id)
    {
        return [id](Graphics& g, Box b, bool over, bool)
        {
            g.setColour(wash(pink,over ? 0.18f : 0.08f));
            g.fillRoundedRectangle(b.reduced(1),8);
            icon(g,id,b.withSizeKeepingCentre(17,17),accentText(pink));
        };
    }
    void finishEdit() override { graph.finish(); number.hideEditor(true); }
    void refresh()
    {
        if (!number.isBeingEdited()) number.setText(graph.value(graph.selected),dontSendNotification);
        number.setTitle(graph.frequency(graph.selected)+"  "+tr(*this,"param.gain"));
        graph.setDescription(number.getTitle()+"  "+graph.value(graph.selected));
        setAvailable(prev,graph.selected>0);
        setAvailable(nextBand,graph.selected+1<graph.grid.size);
        setAvailable(flat,!graph.flat());
        setAvailable(undo,graph.canUndo());
        setAvailable(redo,graph.canRedo());
        repaint();
    }
    void translateControls() override
    {
        PlotCard::translateControls();
        graph.setTitle(tr(*this,titleOf(eqOn)));
        for (auto* b : {&prev,&nextBand,&undo,&redo,&flat}) b->setTitle(tr(*this,b->getName()));
        undo.setTooltip(undo.getTitle()+"   Ctrl+Z");
        redo.setTooltip(redo.getTitle()+"   Ctrl+Y");
        flat.setTooltip(tr(*this,"eq.flattenHint"));
        number.setTooltip(tr(*this,"hint.editValue"));
        refresh();
    }
    void resized() override
    {
        toggle->setBounds(getWidth()-67,9,52,35);
        choices->setBounds(370,9,278,36);
        const int y = getHeight()-43;
        graph.setBounds(17,52,698,y-59);
        prev.setBounds(17,y,32,30);
        nextBand.setBounds(136,y,32,30);
        number.setBounds(176,y+1,92,28);
        undo.setBounds(474,y,76,30);
        redo.setBounds(555,y,76,30);
        flat.setBounds(643,y,72,30);
    }
    void paint(Graphics& g) override
    {
        Card::paint(g);
        label(g,tr(*this,"param.bands"),{302,9,64,36},14,muted,true);
        const auto y = (float)prev.getY();
        label(g,graph.frequency(graph.selected),{49,y,87,30},14.5f,ink,true);
        g.setColour(wash(colour));
        g.fillRoundedRectangle(number.getBounds().toFloat(),8);
    }
    GraphicPlot graph;
    GraphicValue number {graph};
    int typing = -1;
    Action prev,nextBand,flat,undo,redo;
    ParameterAttachment bank;
};

struct DynamicCard final : PlotCard
{
    explicit DynamicCard(State& state)
        : PlotCard(state,dynamicEqOn,pulse,purple,dynamicBands),
          picker(10,colour,[this](int i) { showBand(i); }),
          count(*state.getParameter(defs[dynamicBands].id),[this](float v)
          {
              picker.setCount(1+roundToInt(v));
          })
    {
        addAndMakeVisible(picker);
        for (int i=0; i<10; ++i)
        {
            for (auto k : {filterFreq,filterQ,filterGain,filterThreshold,filterAttack,filterRelease})
                addChildComponent(controls.add(new Control(state,dynamicKey(i,k),colour)));
            addChildComponent(shapes.add(new Choices(state,dynamicStart[i],colour,false)));
            plot.addBand(state,i,control(dynamicKey(i,filterFreq)).slider,control(dynamicKey(i,filterGain)).slider,
                         control(dynamicKey(i,filterQ)).slider);
        }
        plot.pick = [this](int i){ picker.select(i); };
        addAndMakeVisible(plot);
        count.sendInitialUpdate();
    }
    String inactiveReason() const override
    {
        for (int i=0; i<picker.count; ++i)
            if (std::abs(control(dynamicKey(i,filterGain)).slider.getValue())>0.05) return {};
        return "hint.flatDynamic";
    }
    void finishEdit() override { plot.finish(); }
    void showBand(int index)
    {
        plot.show(index,picker.count);
        for (int i=0; i<shapes.size(); ++i)
        {
            shapes[i]->setVisible(i==index);
            for (int j=0; j<6; ++j) controls[6*i+j]->setVisible(i==index);
        }
        repaint();
    }
    void translateControls() override
    {
        PlotCard::translateControls();
        for (auto* shape : shapes) shape->translateControls();
        plot.setTitle(tr(*this,"eq.targetResponse"));
        plot.setTooltip(tr(*this,"eq.dragHint"));
        for (auto* item : picker.items) item->setTitle(tr(*this,"band.edit")+" "+item->getName());
    }
    void resized() override
    {
        toggle->setBounds(getWidth()-67,9,52,35);
        choices->setBounds(302,9,346,35);
        picker.setBounds(110,49,345,33);
        for (int i=0; i<10; ++i)
        {
            shapes[i]->setBounds(465,48,250,35);
            for (int j=0; j<6; ++j) controls[i*6+j]->setBounds(12+118*j,getHeight()-57,118,44);
        }
        plot.setBounds(17,86,698,getHeight()-145);
    }
    void paint(Graphics& g) override
    {
        Card::paint(g);
        label(g,tr(*this,"param.bands"),{232,9,67,35},14,muted,true);
        label(g,tr(*this,"band.edit"),{15,49,91,33},14,muted,true);
        const int left = picker.getX()+picker.items[picker.count-1]->getRight()+9;
        if (left < 326)
            label(g,tr(*this,"eq.targetResponse"),{(float)left,49,455.0f-left,33},13,muted,false,Justification::centredLeft);
    }
    OwnedArray<Choices> shapes;
    FilterPlot plot;
    BandPicker picker;
    ParameterAttachment count;
};
}
