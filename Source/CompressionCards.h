#pragma once
#include "EqualizerCards.h"
#include "CrossoverPlot.h"
#include "CompressionPlot.h"

namespace viperhost::ui
{
// FET and each crossover band share a layout and the exact same parameter map.
struct CompressionCard final : Card
{
    CompressionCard(State& state, CompressorKeys keys, int index = -1)
        : Card(state,index < 0 ? fetOn : keys.enabled(),pulse,index < 0 ? pink : purple,{}),
          ids(keys), band(index)
    {
        headerLimit = index < 0 ? 490 : 164;
        for (auto k : {ids.threshold,ids.ratio,ids.attack,ids.release,ids.field(fetKnee),ids.field(fetGain),
                       ids.field(fetKneeMulti),ids.field(fetMaxAttack),ids.field(fetMaxRelease),
                       ids.field(fetCrest),ids.field(fetAdapt),ids.field(fetSlope)})
            addAndMakeVisible(controls.add(new Control(state,k,colour)));
        for (auto k : {fetRaw,fetAttackAuto,fetReleaseAuto,fetKneeAuto,fetGainAuto,fetNoClip})
        {
            const auto id = ids.field(k);
            addAndMakeVisible(switches.add(new Switch(state,id,colour)));
            observe(state,id);
        }
        if (band>=0) observe(state,independentRatios);
        else
        {
            graph = std::make_unique<CompressionPlot>(*this);
            addAndMakeVisible(*graph);
            for (auto k : {fetThreshold,fetRatio,fetSlope,fetKnee})
            {
                auto& c = control(k);
                c.slider.onValueChange = [this,&c]{ c.refresh(); graph->repaint(); };
            }
        }
        for (auto* attachment : links) attachment->sendInitialUpdate();
    }
    void observe(State& state, Key id)
    {
        links.add(new ParameterAttachment(*state.getParameter(defs[id].id),[this,&state](float)
        {
            const auto on = [&state](Key k) { return state.getParameter(defs[k].id)->getValue()>0.5f; };
            const auto active = [&](Key k) { return on(ids.field(k)); };
            const bool linked = band>=0 && !on(independentRatios);
            const bool raw = !linked && active(fetRaw);
            control(ids.ratio).setVisible(!raw);
            control(ids.field(fetSlope)).setVisible(raw);
            const bool knee = active(fetKneeAuto), gain = active(fetGainAuto);
            if (graph) graph->setMode(knee,raw);
            const bool attack = active(fetAttackAuto), release = active(fetReleaseAuto);
            // Keep inactive settings editable so they can be prepared before switching.
            control(ids.ratio).setEmphasised(!linked && !knee);
            control(ids.field(fetSlope)).setEmphasised(!knee);
            control(ids.attack).setEmphasised(!attack);
            control(ids.release).setEmphasised(!release);
            control(ids.field(fetKnee)).setEmphasised(!knee);
            control(ids.field(fetGain)).setEmphasised(!gain);
            control(ids.field(fetKneeMulti)).setEmphasised(knee);
            control(ids.field(fetMaxAttack)).setEmphasised(attack);
            control(ids.field(fetMaxRelease)).setEmphasised(release);
            control(ids.field(fetCrest)).setEmphasised(attack || release);
            control(ids.field(fetAdapt)).setEmphasised(gain || knee);
            switches[0]->emphasised = !linked && !knee;
            switches[5]->emphasised = gain;
            repaint();
        }));
    }
    void resized() override
    {
        toggle->setBounds(getWidth()-67,9,52,35);
        const int h = graph ? 212 : (getHeight()-96)/2;
        if (graph) graph->setBounds(18,53,315,202);
        for (int i=0; i<6; ++i)
        {
            if (graph)
            {
                const int slots[] {0,1,3,4,2,5};
                const int slot = slots[i];
                controls[i]->setBounds(342+125*(slot%3),49+106*(slot/3),125,103);
            }
            else controls[i]->setBounds(12+118*i,49,118,h);
            switches[i]->setBounds(10+119*i,50+h,114,32);
        }
        controls.getLast()->setBounds(controls[1]->getBounds());
        for (int i=0; i<5; ++i)
            controls[6+i]->setBounds(16+140*i,87+h,140,getHeight()-96-h);
    }
    void translateControls() override
    {
        Card::translateControls();
        if (graph)
        {
            graph->setTitle(tr(*this,u8"输入与输出 · 补偿前"));
            graph->setTooltip(tr(*this,u8"左右拖动粉色点调阈值，上下拖动紫色点调压缩比"));
        }
        for (auto* sw : switches)
        {
            const auto text = tr(*this,sw->button.getName());
            sw->button.setTitle(text);
            sw->button.setTooltip(text);
        }
    }
    void paint(Graphics& g) override
    {
        Card::paint(g);
        if (band<0) label(g,tr(*this,u8"浅色项在当前模式下不生效"),{342,10,304,35},13,muted,false,Justification::centredRight);
        g.setColour(wash(colour,0.055f));
        g.fillRoundedRectangle(11,(float)switches[0]->getY(),710,32,10);
        g.setColour(wash(colour,0.18f));
        for (int i=1; i<switches.size(); ++i)
            g.drawVerticalLine(switches[i]->getX()-3,switches[i]->getY()+7,switches[i]->getBottom()-7);
    }
    CompressorKeys ids;
    void finishEdit() override { if (graph) graph->finish(); }
    int band;
    std::unique_ptr<CompressionPlot> graph;
    OwnedArray<Switch> switches;
    OwnedArray<ParameterAttachment> links;
};

struct SplitCard final : Card
{
    explicit SplitCard(State& state)
        : Card(state,triOn,layers,pink,{triRatio,split3a,split3b,split5a,split5b,split5c,split5d},multiBands),
          independent(state,independentRatios,colour),
          graph(*this),
          picker(5,purple,[this](int index)
          {
              graph.selected=index;
              graph.repaint();
              for (int i=0; i<bands.size(); ++i)
                  bands[i]->setVisible(i==bandIndex(picker.count,index));
          }),
          count(*state.getParameter(defs[multiBands].id),[this](float value)
          {
              const int n = value>0.5f ? 5 : 3;
              graph.configure(n);
              picker.setCount(n);
              for (auto* c : controls)
                  c->setVisible(c->key == triRatio || (c->key < split5a) == (n==3));
              resized();
              repaint();
          }),
          separate(*state.getParameter(defs[independentRatios].id),[this](float v)
          {
              control(triRatio).setEmphasised(v<=0.5f);
          })
    {
        headerLimit = 209;
        addAndMakeVisible(independent);
        addAndMakeVisible(graph);
        picker.maxWidth = 99;
        addAndMakeVisible(picker);
        for (int i=0; i<5; ++i)
            addChildComponent(bands.add(new CompressionCard(state,multiKeys[i],i)));
        picker.describe = [this](int i)
        {
            const String names[] {u8"低频",u8"中低频",u8"中频",u8"中高频",u8"高频"};
            return String(i+1)+"  "+tr(*this,names[bandIndex(picker.count,i)]);
        };
        graph.pick = [this](int i) { picker.select(i); };
        graph.describe = picker.describe;
        for (int n : {3,5})
            for (int i=0; i<n-1; ++i)
            {
                const Key k = crossoverKey(n,i);
                control(k).displayedValue = [this,n,i]
                {
                    Values v {};
                    for (int j=0; j<=i; ++j)
                    {
                        auto id = crossoverKey(n,j);
                        v[id] = (float)control(id).slider.getValue();
                    }
                    return crossover(v,n,i);
                };
                control(k).slider.onValueChange = [this,n,i]
                {
                    for (int j=i; j<n-1; ++j) control(crossoverKey(n,j)).refresh();
                    graph.repaint();
                };
            }
        count.sendInitialUpdate();
        separate.sendInitialUpdate();
    }
    void translateControls() override
    {
        Card::translateControls();
        for (auto* c : bands) c->translateControls();
        for (auto* item : picker.items) item->setTitle(tr(*this,u8"编辑频段")+" "+item->getName());
        independent.button.setTitle(tr(*this,u8"独立压缩比"));
        independent.button.setTooltip(tr(*this,u8"关闭时各段共用压缩比"));
        graph.setTitle(tr(*this,titleOf(triOn)));
        graph.setTooltip(tr(*this,u8"拖动分界调分频，点击色块编辑该段"));
    }
    void resized() override
    {
        toggle->setBounds(665,9,52,35);
        choices->setBounds(278,9,145,35);
        independent.setBounds(476,9,154,35);
        const int h = 96;
        control(triRatio).setBounds(15,51,140,h);
        graph.setBounds(160,51,550,48);
        for (int n : {3,5})
            for (int i=0; i<n-1; ++i)
            {
                const int w = 560/(n-1);
                control(crossoverKey(n,i)).setBounds(155+w*i,102,w,43);
            }
        for (auto* c : bands) c->setBounds(0,bandTop,732,getHeight()-bandTop);
        picker.setBounds(166,bandTop+8,493,36);
        picker.toFront(false);
    }
    void paint(Graphics& g) override
    {
        // The individual compression panels draw their own lower card.
        Graphics::ScopedSaveState save(g);
        g.reduceClipRegion(0,0,getWidth(),bandTop-3);
        paintSurface(g,{1,1,730,bandTop-13});
        label(g,tr(*this,titleOf(triOn)),{62,10,145,35},18,ink,true,Justification::centredLeft);
        label(g,tr(*this,u8"段数"),{207,9,69,35},14,muted,true);
    }
    void finishEdit() override
    {
        graph.finish();
        for (auto* c : bands) c->finishAllEdits();
    }
    static constexpr int bandTop = 168;
    Switch independent;
    CrossoverPlot graph;
    BandPicker picker;
    OwnedArray<CompressionCard> bands;
    ParameterAttachment count,separate;
};
}
