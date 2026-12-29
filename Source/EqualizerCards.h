#pragma once
#include "Controls.h"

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
            items[i]->setToggleState(i==selected,dontSendNotification);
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
};

struct GraphicCard final : Card
{
    explicit GraphicCard(State& state)
        : Card(state,eqOn,equaliser,pink,{},eqBands),
          bank(*state.getParameter(defs[eqBands].id),[this](float v)
          {
              selected = roundToInt(v);
              resized();
              repaint();
          })
    {
        headerLimit = 213;
        for (auto grid : graphicBanks)
            for (int i=0; i<grid.size; ++i)
                addChildComponent(controls.add(new Control(state,offsetKey(grid.start,i),colour)));
        bank.sendInitialUpdate();
    }
    void resized() override
    {
        toggle->setBounds(getWidth()-67,9,52,35);
        choices->setBounds(370,9,278,36);
        for (const auto grid : graphicBanks)
        {
            const bool active = grid.start == graphicBanks[selected].start;
            const int n = grid.size;
            const int columns = n>15 ? (n+1)/2 : n;
            const int h = n>15 ? 93 : 177;
            for (int i=0; i<n; ++i)
            {
                auto& value = control(offsetKey(grid.start,i));
                const int col = i%columns;
                const int count = i<columns ? columns : n-columns;
                const int w = getWidth()-34;
                const int x = col*w/count;
                value.setBounds(17+x,49+(i/columns)*h,(col+1)*w/count-x,h);
                value.setVisible(active);
            }
        }
    }
    void paint(Graphics& g) override
    {
        Card::paint(g);
        label(g,tr(*this,u8"段数"),{302,9,64,36},14,muted,true);
        const auto grid = graphicBanks[selected];
        for (int i : {0,(grid.size+1)/2})
        {
            auto& c = control(offsetKey(grid.start,i));
            g.setColour(wash(colour,0.32f));
            g.drawHorizontalLine(c.getY()+c.slider.getHeight()/2,20,getWidth()-20);
            if (grid.size<=15) break;
            if (i==0)
            {
                g.setColour(rim);
                g.drawHorizontalLine(c.getBottom(),20,getWidth()-20);
            }
        }
        label(g,u8"±12 dB",{219,9,78,36},14,muted,true);
    }
    int selected = 0;
    ParameterAttachment bank;
};

struct DynamicCard final : Card
{
    explicit DynamicCard(State& state)
        : Card(state,dynamicEqOn,pulse,purple,{},dynamicBands),
          picker(10,colour,[this](int i) { showBand(i); }),
          count(*state.getParameter(defs[dynamicBands].id),[this](float v)
          {
              picker.setCount(1+roundToInt(v));
              for (auto* plot : plots) plot->visibleBands = picker.count;
          })
    {
        headerLimit = 231;
        addAndMakeVisible(picker);
        for (int i=0; i<10; ++i)
        {
            for (auto k : {filterFreq,filterQ,filterGain,filterThreshold,filterAttack,filterRelease})
                addChildComponent(controls.add(new Control(state,dynamicKey(i,k),colour)));
            addChildComponent(shapes.add(new Choices(state,dynamicStart[i],colour,false)));
            addChildComponent(plots.add(new FilterPlot(state,control(dynamicKey(i,filterFreq)).slider,
                control(dynamicKey(i,filterGain)).slider,control(dynamicKey(i,filterQ)).slider,colour,i)));
        }
        for (int i=0; i<10; ++i)
        {
            auto& f = control(dynamicKey(i,filterFreq));
            auto& a = control(dynamicKey(i,filterGain));
            for (auto* plot : plots) plot->markers[i] = {&f.slider,&a.slider};
            plots[i]->pick = [this](int n){ picker.select(n); };
            for (auto* c : {&f,&a})
                c->slider.onValueChange = [this,c]{ c->refresh(); plots[picker.selected]->repaint(); };
        }
        count.sendInitialUpdate();
    }
    void showBand(int index)
    {
        for (int i=0; i<plots.size(); ++i)
        {
            shapes[i]->setVisible(i==index);
            plots[i]->setVisible(i==index);
            for (int j=0; j<6; ++j) controls[6*i+j]->setVisible(i==index);
        }
        repaint();
    }
    void translateControls() override
    {
        Card::translateControls();
        for (auto* shape : shapes)
            for (auto* item : shape->items) item->setTitle(tr(*this,item->getName()));
        for (auto* plot : plots)
        {
            plot->setTitle(tr(*this,u8"目标频响"));
            plot->setTooltip(tr(*this,u8"拖动调节频率和增益，滚轮调节 Q 值或斜率，双击复位频率和增益"));
        }
        for (auto* item : picker.items) item->setTitle(tr(*this,u8"编辑频段")+" "+item->getName());
    }
    void resized() override
    {
        toggle->setBounds(getWidth()-67,9,52,35);
        choices->setBounds(302,9,346,35);
        picker.setBounds(110,49,345,33);
        for (int i=0; i<10; ++i)
        {
            shapes[i]->setBounds(465,48,250,35);
            plots[i]->setBounds(17,88,343,93);
            control(dynamicKey(i,filterFreq)).setBounds(16,184,178,46);
            control(dynamicKey(i,filterGain)).setBounds(198,184,163,46);
            int x=365;
            for (auto id : {filterQ,filterThreshold,filterAttack,filterRelease})
            {
                control(dynamicKey(i,id)).setBounds(x,89,87,137);
                x+=87;
            }
        }
    }
    void paint(Graphics& g) override
    {
        Card::paint(g);
        label(g,tr(*this,u8"段数"),{232,9,67,35},14,muted,true);
        label(g,tr(*this,u8"编辑频段"),{15,49,91,33},14,muted,true);
        const int left = picker.getX()+picker.items[picker.count-1]->getRight()+9;
        if (left < 326)
            label(g,tr(*this,u8"目标频响"),{(float)left,49,455.0f-left,33},13,muted,false,Justification::centredLeft);
    }
    OwnedArray<Choices> shapes;
    OwnedArray<FilterPlot> plots;
    BandPicker picker;
    ParameterAttachment count;
};
}
