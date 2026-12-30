#include "Editor.h"
#include "ChannelCard.h"
#include "CompressionCards.h"
#include "CorrectionCard.h"
#include "PadCard.h"
#include "Spectrum.h"

namespace viperhost
{
using namespace ui;
namespace
{
constexpr int panelW = 1064, panelH = 680;
constexpr int column = 312, rackWidth = 732;

void drawBackdrop(Graphics& g, int language, const String& hint)
{
    g.setGradientFill(ColourGradient(Colour(0xfffff1f6), 40,80, Colour(0xfff0edfc), 1024,665,false));
    g.fillAll();
    g.setColour(white);
    g.fillRect(0,0,panelW,74);
    g.setColour(rim);
    g.drawHorizontalLine(74,0,panelW);
    g.drawVerticalLine(293,21,53);
    g.setColour(Colour(0xff583967));
    g.fillRoundedRectangle(25,13,48,48,13.6f);
    constexpr float heights[] { 10.4f,24,33.6f,19.2f,10.4f };
    for (int i=0; i<5; ++i)
    {
        g.setColour(i<2 ? Colour(0xffff96bb) : i>2 ? Colour(0xffcfb7ff) : white);
        g.fillRoundedRectangle(32.2f+7.2f*i,37-heights[i]*0.5f,4.8f,heights[i],2.4f);
    }
    star(g,77,14,6,peach);
    star(g,21,59,5,purple);
    g.setColour(ink);
    g.setFont(Font(FontOptions("Segoe UI",33,Font::bold)).withExtraKerningFactor(-0.035f));
    g.drawText("ViPER4Host",88,11,205,50,Justification::centredLeft);
    label(g,translate(language,u8"语言"),{594,15,86,44},15,muted,true);
    plate(g,{column,91,rackWidth,50},17,white,rim,2);
    const Box monitor(20,91,274,349);
    g.setColour(ink.withAlpha(0.13f));
    g.fillRoundedRectangle(monitor.translated(0,3),20);
    g.setGradientFill(ColourGradient(monitorTop,monitor.getTopLeft(),monitorBottom,monitor.getBottomRight(),false));
    g.fillRoundedRectangle(monitor,20);
    g.setColour(white.withAlpha(0.14f));
    g.drawHorizontalLine(344,40,274);

    plate(g,{20,454,274,194},20);
    icon(g,equaliser,{40,471,20,20},purple);
    label(g,translate(language,u8"主控"),{69,464,200,34},18.5f,ink,true,Justification::centredLeft);
    label(g,"ViPERDSP    /    ViPER4Host    " JucePlugin_VersionString, {20,650,274,27},13,muted,true);
    label(g,translate(language,hint),{column+6,650,rackWidth-12,27},13.5f,muted,false,Justification::centredLeft);
}

struct Meters final : Component
{
    void update(Processor& processor)
    {
        bool changed = false;
        for (int i = 0; i < 2; ++i)
        {
            const float peak = processor.peaks[i].exchange(0);
            const float now = std::max(Decibels::gainToDecibels(peak,-60.0f), db[i]-1.1f);
            changed |= now != db[i];
            db[i] = now;
        }
        if (changed) repaint();
    }
    void paint(Graphics& g) override
    {
        label(g,tr(*this,u8"输出电平"),{0,0,120,24},16,white,true,Justification::centredLeft);
        label(g,"PEAK  /  dBFS",{120,0,112,24},13,monitorText,true,Justification::centredRight);
        for (int i = 0; i < 2; ++i)
        {
            const float y = 31.0f + i*24;
            label(g,i ? "R" : "L",{0,y,14,20},14,channels[i],true,Justification::centredLeft);
            for (int j = 0; j < 28; ++j)
            {
                const float threshold = -60.0f + (j+1)*60.0f/28;
                const auto c = threshold > -4 ? Colour(0xffff786e) : threshold > -12 ? Colour(0xffffc779) : channels[i];
                g.setColour(db[i] >= threshold ? c : white.withAlpha(0.13f));
                g.fillRoundedRectangle(18+j*5.85f,y+3,4.3f,14,1.2f);
            }
            label(g,db[i] <= -60 ? String(u8"−∞") : String(db[i],1),{184,y,48,20},
                  14,db[i] >= -0.1f ? Colour(0xffff9089) : white,true,Justification::centredRight);
        }
    }
    float db[2] { -60,-60 };
};

}

struct Editor::Panel final : Component, private Timer
{
    enum Page { tonePage, bassPage, eqPage, spacePage, compressionPage, correctionPage, outputPage, pageCount };
    struct PageContent
    {
        OwnedArray<Card> cards[2];
        OwnedArray<Action> subTabs;
        int selected = 0;
        bool enabled(int section) const
        {
            for (auto* card : cards[section])
                if (card->toggle && card->toggle->button.getToggleState()) return true;
            return false;
        }
    };

    explicit Panel(Processor& p)
        : processor(p), spectrum(p.spectrum), global(p.state,bypass,pink), blend(p.state,mix,purple), volume(p.state,output,pink)
    {
        setLookAndFeel(&look);
        setSize(panelW,panelH);
        auto put = [this](Component& item, int x, int y, int w, int h)
        {
            addAndMakeVisible(item);
            item.setBounds(x,y,w,h);
        };
        put(spectrum,38,106,238,236);
        put(meters,41,352,232,82);
        put(blend,34,508,246,55);
        put(volume,34,575,246,55);
        put(global,897,13,146,48);
        put(languages,686,15,184,44);
        languages.addItem(u8"简体中文",1);
        languages.addItem("English",2);
        languages.addItem(u8"日本語",3);
        languages.setComponentID("language");
        languages.onChange = [this]
        {
            processor.language.store(jlimit(0,2,languages.getSelectedId()-1));
            translateEditor();
        };
        const String names[] { u8"音色",u8"低音",u8"均衡",u8"空间",u8"压缩",u8"校正",u8"输出" };
        const Icon glyphs[] { sparkle,wave,equaliser,space,pulse,headphones,level };
        static_assert(std::size(names)==pageCount && std::size(glyphs)==pageCount);
        for (int i = 0; i < pageCount; ++i)
        {
            auto* tab = tabs.add(new Action(names[i], [this,i,name=names[i],id=glyphs[i]](Graphics& g,Box b,bool over,bool active)
            {
                if (active)
                    filledButton(g,b.reduced(1),12,pink,over);
                else if (over)
                {
                    g.setColour(wash(pink));
                    g.fillRoundedRectangle(b.reduced(1),12);
                }
                const auto col = active ? white : over ? solid(pink) : muted;
                const auto title = tr(*this,name);
                const float x = b.getCentreX() - tabContentWidth(title)*0.5f;
                icon(g,id,{x,b.getCentreY()-9,18,18},col);
                label(g,title,b.withLeft(x+23),tabSize(),col,true,Justification::centredLeft);
                if (!active && (pages[i].enabled(0) || pages[i].enabled(1)))
                {
                    g.setColour(pink);
                    g.fillEllipse(b.getRight()-10,5,6,6);
                }
            }));
            tab->setComponentID("tab" + String(i));
            tab->setToggleable(true);
            tab->onClick = [this,i]{ showPage(i); };
            addAndMakeVisible(tab);
        }
        auto subTab = [this](Page page, String id, String name, Icon glyph)
        {
            auto& group = pages[page].subTabs;
            const int index = group.size();
            auto* button = group.add(new Action(name,[this,name,glyph,page,index](Graphics& g,Box b,bool over,bool selected)
            {
                const auto col = selected ? solid(purple) : over ? ink : muted;
                const auto title = tr(*this,name);
                const float x = b.getCentreX() - (23 + GlyphArrangement::getStringWidth(font(15,true),title))*0.5f;
                plate(g,b.reduced(1),12,selected ? white : wash(purple,over ? 0.12f : 0.055f),
                      selected ? wash(purple,0.65f) : rim,selected ? 1.5f : 0);
                icon(g,glyph,{x,b.getCentreY()-9,18,18},col);
                label(g,title,b.withLeft(x+23),15,col,true,Justification::centredLeft);
                if (!selected && pages[page].enabled(index))
                {
                    g.setColour(purple);
                    g.fillEllipse(b.getRight()-19,b.getCentreY()-3,6,6);
                }
            }));
            button->setComponentID(id);
            button->setToggleable(true);
            button->onClick = [this,page,index]
            {
                pages[page].selected = index;
                showPage(page);
            };
            addChildComponent(button);
            button->setBounds(column+373*index,152,359,38);
        };
        subTab(spacePage,"spaceField",u8"声场与混响",space);
        subTab(spacePage,"spaceHeadphones",u8"耳机",headphones);
        subTab(compressionPage,"compressionFet",u8"FET 压缩",pulse);
        subTab(compressionPage,"compressionBands",u8"多段压缩",layers);

        auto place = [this](Page page, Card* card, Rectangle<int> bounds, int section=0)
        {
            addChildComponent(pages[page].cards[section].add(card));
            card->setBounds(bounds);
            if (card->toggle)
                card->toggle->button.onClick = [this,page,card]
                {
                    card->repaint();
                    tabs[page]->repaint();
                    for (auto* t : pages[page].subTabs) t->repaint();
                };
        };
        auto grid = [](int slot, int top=157)
        {
            const int height = (652-top-13)/2;
            return Rectangle<int>(column+(slot%2)*373,top+(slot/2)*(height+13),359,height);
        };
        auto add = [&](Page page, Key key, Icon glyph, std::initializer_list<Key> knobs,
                       Key mode = numKeys, String note = {})
        {
            const int n = pages[page].cards[0].size();
            const bool pad = key==spectrumOn || key==tubeOn || key==bassOn || key==monoOn || key==psyOn || key==fieldOn;
            auto* card = pad ? new PadCard(p.state,key,glyph,accents[n],knobs,mode)
                             : new Card(p.state,key,glyph,accents[n],knobs,mode,note);
            auto bounds = grid(n,page==spacePage ? 201 : 157);
            if (page==bassPage)
                bounds = n<3 ? Rectangle<int>(column+248*n,157,236,267) : Rectangle<int>(column,437,rackWidth,215);
            place(page,card,bounds);
        };
        add(tonePage,clarityOn,sparkle,{clarityGain},clarityMode);
        add(tonePage,spectrumOn,level,{spectrumFreq,exciter});
        add(tonePage,tubeOn,tube,{tubeDrive,tubeMix},tubeType);
        add(tonePage,analogOn,wave,{},analogMode,u8"切换模型后预热约 0.25 秒");

        add(bassPage,bassOn,wave,{bassFreq,bassGain},bassMode);
        add(bassPage,monoOn,note,{monoFreq,monoGain},monoMode);
        add(bassPage,psyOn,heart,{psyCut,psyIntensity,psyOriginal},psyOrder);
        add(bassPage,systemOn,wave,{strength,sideLow,sideHigh,xLow,xHigh,yLow,yHigh});

        graphicCard = new GraphicCard(p.state);
        place(eqPage,graphicCard,{column,157,rackWidth,245});
        dynamicCard = new DynamicCard(p.state);
        place(eqPage,dynamicCard,{column,410,rackWidth,242});
        for (auto* card : std::array<PlotCard*,2>{graphicCard,dynamicCard})
            card->zoom.onClick = [this,card]
            {
                card->updateZoomTitle();
                showPage(eqPage);
            };

        add(spacePage,fieldOn,space,{widen,depth,centre});
        add(spacePage,diffOn,style::clock,{delayMs,diffWet,diffLP},diffSide);
        place(spacePage,new ImagerCard(p.state),grid(2,201));
        add(spacePage,reverbOn,reverb,{room,damp,width,wet,reverbDry});
        vheCard = new Card(p.state,vheOn,headphones,pink,{},vheLevel,u8"仅支持 44.1 / 48 kHz");
        place(spacePage,vheCard,{column,201,rackWidth,219},1);
        place(spacePage,new Card(p.state,cureOn,space,purple,{},curePreset,u8"截止频率 / 标称反馈量"),
              {column,433,rackWidth,219},1);

        place(compressionPage,new CompressionCard(p.state,fetKeys),{column,201,rackWidth,451});
        place(compressionPage,new SplitCard(p.state),{column,201,rackWidth,451},1);

        place(correctionPage,new CorrectionCard(p.state,p.correction,irOn),grid(0));
        place(correctionPage,new CorrectionCard(p.state,p.correction,ddcOn),grid(1));
        place(correctionPage,new Card(p.state,speakerOn,speaker,purple,{},numKeys,u8"为小型扬声器调整频率响应"),
              {column,411,rackWidth,241});

        add(outputPage,playOn,note,{playStrength,playMax,playLevel});
        add(outputPage,lufsOn,level,{target,maxGain},lufsSpeed);
        place(outputPage,new ChannelCard(p.state),grid(2));
        add(outputPage,ceiling,shield,{ceiling});

        translateEditor();
        showPage(tonePage);
        timerCallback();
        startTimerHz(25);
    }

    ~Panel() override
    {
        stopTimer();
        setLookAndFeel(nullptr);
    }

    void showPage(int index)
    {
        currentPage = index;
        repaint(column,652,rackWidth,28);
        for (int i = 0; i < tabs.size(); ++i)
        {
            tabs[i]->setToggleState(i==index,dontSendNotification);
            auto& page = pages[i];
            for (int j=0; j<page.subTabs.size(); ++j)
            {
                page.subTabs[j]->setToggleState(j==page.selected,dontSendNotification);
                page.subTabs[j]->setVisible(i==index);
            }
            for (int j=0; j<2; ++j)
                for (auto* card : page.cards[j])
                {
                    const bool hidden = (card==graphicCard && dynamicCard->zoom.getToggleState())
                                     || (card==dynamicCard && graphicCard->zoom.getToggleState());
                    card->setVisible(i==index && j==page.selected && !hidden);
                }
        }
        const Rectangle<int> full {column,157,rackWidth,495};
        graphicCard->setBounds(graphicCard->zoom.getToggleState() ? full : full.withHeight(245));
        dynamicCard->setBounds(dynamicCard->zoom.getToggleState() ? full : full.withTop(410));
    }

    bool keyPressed(const KeyPress& key) override
    {
        if (key==KeyPress::escapeKey && currentPage==eqPage)
            for (auto* card : std::array<PlotCard*,2>{graphicCard,dynamicCard})
                if (card->zoom.getToggleState())
                {
                    card->zoom.setToggleState(false,sendNotificationSync);
                    return true;
                }
        return false;
    }

    float tabSize() const { return look.language == 0 ? 16.5f : 14.5f; }
    float tabContentWidth(const String& name) const
    {
        return 23.0f + GlyphArrangement::getStringWidth(font(tabSize(),true),name);
    }

    void translateEditor()
    {
        look.language = processor.language.load();
        languages.setSelectedId(look.language+1,dontSendNotification);
        languages.setTitle(tr(*this,u8"语言"));
        spectrum.setTitle(tr(*this,u8"实时频谱"));
        spectrum.setTooltip(tr(*this,u8"点击锁定频点，再点一次解锁"));
        global.button.setTitle(tr(*this,u8"旁路"));
        global.button.setTooltip(tr(*this,u8"效果开关"));
        // Keep the same icon and text gap in every language. Share unused space evenly.
        float spare = rackWidth - 12;
        for (auto* tab : tabs)
        {
            tab->setTitle(tr(*this,tab->getName()));
            spare -= tabContentWidth(tab->getTitle());
        }
        float x = column + 6;
        for (auto* tab : tabs)
        {
            const int left = roundToInt(x);
            x += tabContentWidth(tab->getTitle()) + spare/tabs.size();
            tab->setBounds(left,96,roundToInt(x)-left,40);
        }
        blend.translateControl();
        volume.translateControl();
        for (auto& page : pages)
        {
            for (auto* tab : page.subTabs) tab->setTitle(tr(*this,tab->getName()));
            for (auto& section : page.cards)
                for (auto* card : section) card->translateControls();
        }
        repaint();
    }

    void timerCallback() override
    {
        meters.update(processor);
        const auto hz = processor.currentRate.load();
        spectrum.update(hz);
        if (look.language != processor.language.load()) translateEditor();
        const auto revision = processor.correction.revision.load();
        if (rate != hz || revision != fileRevision)
        {
            fileRevision = revision;
            for (auto* c : pages[correctionPage].cards[0])
                if (auto* card = dynamic_cast<CorrectionCard*>(c)) card->update(hz);
            const bool valid = !hz || Correction::supportsProfile(hz);
            vheCard->setEnabled(valid);
            vheCard->setAlpha(valid ? 1.0f : 0.6f);
        }
        if (rate != hz)
        {
            rate = hz;
            dynamicCard->plot.setRate(rate);
            repaint(column,15,280,44);
        }
    }

    String hint() const
    {
        if (currentPage==eqPage) return u8"滚轮调增益或 Q 值，Shift 拖动微调，双击节点复位";
        if (currentPage==tonePage || currentPage==bassPage)
            return u8"横向调 X，纵向调 Y，Shift 拖动微调，点击数值输入";
        if (currentPage==spacePage && pages[spacePage].selected==0)
            return u8"上下拖动调宽度，左右拖动分界调分频";
        if (currentPage==compressionPage)
            return pages[compressionPage].selected ? u8"拖动分界调分频，点击色块编辑该段"
                                                   : u8"左右拖动粉色点调阈值，上下拖动紫色点调压缩比";
        if (currentPage==correctionPage) return u8"将文件拖入对应卡片，再打开开关试听";
        return u8"上下拖动数值调节，点击输入";
    }

    void paint(Graphics& g) override
    {
        drawBackdrop(g,look.language,hint());
        const bool valid = Processor::supportsRate(rate);
        icon(g,headphones,{column+4,27,20,20},valid ? purple : muted);
        String status = rate == 0 ? tr(*this,u8"等待音频设备") : String(rate) + " Hz   /   "
            + (valid ? String(Processor::latency) + " samples" : tr(*this,u8"原声直通"));
        label(g,status,{column+34,15,242,44},15,rate && !valid ? solid(pink) : muted,true,Justification::centredLeft);
    }

    Look look;
    Processor& processor;
    Spectrum spectrum;
    Meters meters;
    Switch global;
    Control blend, volume;
    ComboBox languages;
    int rate = 0, currentPage = tonePage;
    unsigned fileRevision = 0;
    OwnedArray<Action> tabs;
    PageContent pages[pageCount];
    Card* vheCard = nullptr;
    GraphicCard* graphicCard = nullptr;
    DynamicCard* dynamicCard = nullptr;
    TooltipWindow tips { this, 750 };
};

Editor::Editor(Processor& p) : AudioProcessorEditor(p), panel(std::make_unique<Panel>(p))
{
    addAndMakeVisible(*panel);
    setResizable(true,true);
    setResizeLimits(798,510,1596,1020);
    getConstrainer()->setFixedAspectRatio((double)panelW/panelH);
    setSize(panelW,panelH);
}
Editor::~Editor() = default;

void Editor::resized()
{
    const float scale = std::min(getWidth()/(float)panelW,getHeight()/(float)panelH);
    panel->setTransform(AffineTransform::scale(scale)
        .translated((getWidth()-scale*panelW)*0.5f,(getHeight()-scale*panelH)*0.5f));
}

void Editor::paint(Graphics& g) { g.fillAll(Colour(0xfff0edfc)); }
}
