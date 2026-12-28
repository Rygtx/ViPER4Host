#include "Editor.h"
#include "Controls.h"
#include <BinaryData.h>

namespace sakura
{
using namespace ui;
namespace
{
constexpr int panelW = 1064, panelH = 680;
constexpr int column = 312, rackWidth = 732;

void drawBackdrop(Graphics& g)
{
    g.setGradientFill(ColourGradient(Colour(0xffffeff5), 40,80, Colour(0xfff2ecff), 1024,665,false));
    g.fillAll();
    g.setColour(Colour(0x13bf83ac));
    for (int y = 86; y < panelH; y += 14)
        for (int x = 4; x < panelW; x += 14)
            g.fillEllipse((float)x,(float)y,2,2);
    g.setColour(white);
    g.fillRect(0,0,panelW,74);
    g.setColour(rim);
    g.drawHorizontalLine(74,0,panelW);
    flower(g,48,36,24,pink,0.14f);
    star(g,70,17,6,peach);
    g.setColour(ink);
    g.setFont(Font(FontOptions("Arial",32,Font::bold | Font::italic)).withExtraKerningFactor(-0.045f));
    g.drawText("ViPER4Host",83,13,164,46,Justification::centredLeft);
    g.setColour(wash(pink));
    g.fillRoundedRectangle(247,23,90,27,13);
    g.setFont(Font(FontOptions("Arial",14,Font::bold)).withExtraKerningFactor(0.075f));
    g.setColour(pink.darker(0.12f));
    g.drawText("SAKURA",248,23,90,27,Justification::centred);
    plate(g,{434,15,348,44},17,white,rim,2);
    label(g,u8"预设",{382,14,48,45},15,muted,true);

    plate(g,{column,91,rackWidth,50},18,white,rim,2);
    plate(g,{20,91,274,556},23);
    label(g,"ViPERDSP    /    SAKURA    " JucePlugin_VersionString, {644,649,395,27},
          12.5f,muted,true,Justification::centredRight);
    label(g,u8"双击旋钮或滑块复位",{column+6,649,315,27},13.5f,muted,false,Justification::centredLeft);
}

struct Mascot final : Component
{
    Mascot()
    {
        art = Drawable::createFromImageData(BinaryData::Sakura_svg, BinaryData::Sakura_svgSize);
        jassert(art != nullptr);
        setBufferedToImage(true);
    }
    void paint(Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        Path sky;
        sky.addRoundedRectangle(0,0,b.getWidth(),b.getHeight(),22,22,true,true,false,false);
        g.reduceClipRegion(sky);
        g.setGradientFill(ColourGradient(Colour(0xffecdfff),0,0,Colour(0xffffcfe1),180,252,false));
        g.fillAll();
        for (int i = 0; i < 18; ++i)
        {
            const float x = (float) ((13+i*83)%269), y = (float)((16+i*31)%232);
            star(g,x,y,3+(i%4),white);
        }
        for (int i = 0; i < 7; ++i)
        {
            g.setColour(white.withAlpha(0.46f));
            g.fillEllipse(-47.0f+i*47,182.0f+17.0f*(i%3),91,113);
        }
        icon(g,note,{23,47,23,23},purple);
        icon(g,heart,{228,56,20,20},pink);
        star(g,36,85,10,white);
        star(g,245,167,11,white);
        star(g,234,27,9,Colour(0xffffb64d));
        flower(g,21,185,12,white,-0.28f);
        flower(g,254,206,14,white,0.3f);
        if (art)
            art->drawWithin(g,{5,4,262,252},RectanglePlacement::centred,1.0f);
        g.setColour(white);
        for (int i = -1; i <= 12; ++i)
            g.fillEllipse(i*24.0f,244,30,20);
        g.fillRect(0,251,getWidth(),5);
    }
    std::unique_ptr<Drawable> art;
};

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
        label(g,u8"输出电平",{0,0,100,24},16,ink,true,Justification::centredLeft);
        label(g,"PEAK  /  dBFS",{115,0,117,24},12.5f,muted,true,Justification::centredRight);
        for (int i = 0; i < 2; ++i)
        {
            const float y = 31.0f + i*24;
            label(g,i ? "R" : "L",{0,y,14,20},14,muted,true,Justification::centredLeft);
            for (int j = 0; j < 28; ++j)
            {
                const float threshold = -60.0f + (j+1)*60.0f/28;
                auto c = threshold > -4 ? pink : threshold > -12 ? peach : aqua.interpolatedWith(purple, j/30.0f);
                g.setColour(db[i] >= threshold ? c : Colour(0xffefeaf3));
                g.fillRoundedRectangle(18+j*5.85f,y+3,4.3f,14,1.8f);
            }
            label(g,db[i] <= -60 ? String(u8"−∞") : String(db[i],1),{184,y,48,20},
                  14,db[i] >= -0.1f ? pink : ink,true,Justification::centredRight);
        }
    }
    float db[2] { -60,-60 };
};

Action::Painter arrow(Icon id)
{
    return [id](Graphics& g, Box b, bool over, bool)
    {
        if (over || id == style::reset)
        {
            g.setColour(wash(pink,over ? 0.16f : 0.07f));
            g.fillRoundedRectangle(b.reduced(1),14);
        }
        icon(g,id,b.withSizeKeepingCentre(21,21),over ? pink : ink);
    };
}
}

struct Editor::Panel final : Component, private Timer
{
    explicit Panel(Processor& p)
        : processor(p), global(p.state,bypass,pink), blend(p.state,mix,purple,Control::horizontal),
          volume(p.state,output,pink,Control::horizontal)
    {
        setLookAndFeel(&look);
        setSize(panelW,panelH);
        auto put = [this](Component& item, int x, int y, int w, int h)
        {
            addAndMakeVisible(item);
            item.setBounds(x,y,w,h);
        };
        put(mascot,21,92,272,256);
        put(meters,41,356,232,82);
        put(blend,34,452,246,57);
        put(volume,34,521,246,57);
        put(global,897,13,146,48);
        put(prev,439,19,36,36);
        put(nextButton,741,19,36,36);
        put(resetButton,815,17,42,41);
        put(bank,478,19,258,36);
        prev.onClick = [this]{ step(-1); };
        nextButton.onClick = [this]{ step(1); };
        resetButton.setTooltip(u8"恢复原声预设");
        resetButton.onClick = [this]{ selectPreset(0); };
        for (const auto& pset : presets())
            bank.addItem(pset.name,bank.getNumItems()+1);
        bank.setTextWhenNothingSelected(u8"自定义  ·  Custom");
        bank.setTitle(u8"预设");
        bank.setComponentID("presets");
        bank.onChange = [this]{ if (bank.getSelectedId() > 0) selectPreset(bank.getSelectedId()-1); };

        const String names[] { u8"音色",u8"增强",u8"空间",u8"均衡",u8"动态",u8"输出" };
        const Icon glyphs[] { wave,sparkle,space,equaliser,pulse,headphones };
        for (int i = 0; i < 6; ++i)
        {
            auto* tab = tabs.add(new Action(names[i], [name=names[i],id=glyphs[i]](Graphics& g,Box b,bool over,bool active)
            {
                if (over || active)
                {
                    g.setColour(active ? pink : wash(pink));
                    g.fillRoundedRectangle(b.reduced(1),13);
                }
                const auto col = active ? white : over ? pink : muted;
                icon(g,id,{25,9,22,22},col);
                label(g,name,{49,0,49,40},17.5f,col,true);
            }));
            tab->setComponentID("tab" + String(i));
            tab->onClick = [this,i]{ showPage(i); };
            put(*tab,column+6+120*i,96,120,40);
        }
        auto add = [this](int page, Key key, Icon glyph, std::initializer_list<Key> knobs,
                          Key mode = numKeys, String note = {})
        {
            const int n = pages[page].size();
            auto* card = pages[page].add(new Card(processor.state,key,glyph,accents[n],knobs,mode,note));
            addChildComponent(card);
            if (page == 3) card->setBounds(column,157+n*254,rackWidth,241);
            else card->setBounds(column+(n%2)*373,157+(n/2)*254,359,241);
        };
        add(0,bassOn,wave,{bassFreq,bassGain},bassMode);
        add(0,clarityOn,sparkle,{clarityGain},clarityMode);
        add(0,tubeOn,tube,{tubeDrive,tubeMix},tubeType);
        add(0,reverbOn,reverb,{room,damp,width,wet});
        add(1,monoOn,note,{monoFreq,monoGain});
        add(1,psyOn,heart,{psyCut,psyIntensity,psyOrder,psyOriginal});
        add(1,spectrumOn,level,{spectrumFreq,exciter});
        add(1,analogOn,tube,{},analogMode,u8"切换模型后预热约 0.25 秒");
        add(2,fieldOn,space,{widen,centre,depth});
        add(2,diffOn,style::clock,{delayMs,diffWet,diffLP},diffSide);
        add(2,imageOn,layers,{lowWidth,midWidth,highWidth});
        add(2,cureOn,headphones,{},curePreset,u8"串音预设  ·  截止频率 / 反馈量");
        add(3,eqOn,equaliser,{eq31,eq62,eq125,eq250,eq500,eq1k,eq2k,eq4k,eq8k,eq16k});
        add(3,dynamicEqOn,pulse,{filterFreq,filterQ,filterGain,filterThreshold,filterAttack,filterRelease},filterType);
        add(4,fetOn,pulse,{fetThreshold,fetRatio,fetAttack,fetRelease});
        add(4,triOn,layers,{lowThreshold,midThreshold,highThreshold,triRatio});
        add(4,playOn,note,{playStrength,playMax,playLevel});
        add(4,lufsOn,level,{target,maxGain});
        add(5,systemOn,wave,{strength,sideLow,sideHigh});
        add(5,speakerOn,speaker,{},numKeys,u8"为小型扬声器调整频率响应");
        add(5,channelOn,headphones,{leftGain,pan,rightGain});
        add(5,ceiling,shield,{ceiling});

        showPage(0);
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
        for (int i = 0; i < tabs.size(); ++i)
        {
            tabs[i]->setToggleState(i==index,dontSendNotification);
            for (auto* card : pages[i]) card->setVisible(i==index);
        }
    }

    void selectPreset(int index)
    {
        applyPreset(processor.state,index);
        bank.setSelectedId(index+1,dontSendNotification);
        lastPreset = index;
    }

    void step(int direction)
    {
        const int n = (int)presets().size();
        selectPreset((lastPreset + direction + n) % n);
    }

    void timerCallback() override
    {
        meters.update(processor);
        const auto hz = processor.currentRate.load();
        const int selected = matchingPreset(processor.readValues());
        if (selected != bank.getSelectedId()-1)
            bank.setSelectedId(selected+1,dontSendNotification);
        if (selected >= 0) lastPreset = selected;
        if (rate != hz)
        {
            rate = hz;
            repaint(34,587,246,54);
        }
    }

    void paint(Graphics& g) override
    {
        drawBackdrop(g);
        g.setColour(rim);
        g.drawHorizontalLine(443,40,274);
        g.setColour(wash(purple,0.09f));
        g.fillRoundedRectangle(37,596,240,34,13);
        const bool valid = Processor::supportsRate(rate);
        icon(g,headphones,{53,604,18,18},valid ? purple : muted);
        String status = rate == 0 ? String(u8"等待音频设备") : String(rate) + " Hz   /   "
            + (valid ? String(Processor::latency) + " samples" : String(u8"原声直通"));
        label(g,status,{74,596,194,34},14,ink,true);
    }

    Look look;
    Processor& processor;
    Mascot mascot;
    Meters meters;
    Switch global;
    Control blend, volume;
    ComboBox bank;
    int rate = 0, lastPreset = 0;
    Action prev { u8"上一个预设", arrow(previous) };
    Action nextButton { u8"下一个预设", arrow(next) };
    Action resetButton { u8"恢复原声", arrow(style::reset) };
    OwnedArray<Action> tabs;
    OwnedArray<Card> pages[6];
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

void Editor::paint(Graphics& g) { g.fillAll(Colour(0xfff2ecff)); }
}
