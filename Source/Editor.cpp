#include "Editor.h"
#include "Controls.h"


namespace sakura
{
using namespace ui;
namespace
{
constexpr int panelW = 1064, panelH = 680;
constexpr int column = 312, rackWidth = 732;

void drawBackdrop(Graphics& g, int language)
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
    // A cherry blossom with a white five-bar waveform, and a hand-lettered Sakura wordmark.
    flower(g,51,36,28,pink,0.24f);
    g.setColour(pink);
    g.fillEllipse(40,25,22,22);
    for (int i=-2;i<=2;++i)
    {
        const float h = 11.0f-std::abs(i)*3.5f;
        g.setColour(white);
        g.fillRoundedRectangle(49.4f+i*5,36-h,3.2f,2*h,1.5f);
    }
    star(g,79,14,6,peach);
    star(g,22,57,5,purple);
    g.setColour(ink);
    g.setFont(Font(FontOptions("Segoe UI",31,Font::bold)).withExtraKerningFactor(-0.04f));
    g.drawText("ViPER4Host",88,10,158,50,Justification::centredLeft);
    Path script;
    script.startNewSubPath(287,23);
    script.cubicTo(297,7,254,18,266,30);
    script.cubicTo(272,36,296,35,277,48);
    script.cubicTo(263,57,248,48,260,42);
    auto a = [&script](float x)
    {
        script.startNewSubPath(x+15,34);
        script.cubicTo(x+7,24,x-6,49,x+3,49);
        script.quadraticTo(x+9,48,x+16,33);
        script.quadraticTo(x+10,59,x+24,42);
    };
    a(289);
    script.startNewSubPath(311,50);
    script.quadraticTo(325,3,317,23);
    script.lineTo(311,47);
    script.quadraticTo(324,27,328,33);
    script.quadraticTo(331,37,317,41);
    script.quadraticTo(324,57,333,42);
    script.startNewSubPath(336,32);
    script.quadraticTo(324,69,349,32);
    script.quadraticTo(342,67,362,33);
    script.quadraticTo(353,51,368,34);
    script.quadraticTo(373,28,370,38);
    a(374);
    line(g,script,pink,3.8f);
    Path flourish;
    flourish.startNewSubPath(292,58);
    flourish.quadraticTo(364,48,411,55);
    line(g,flourish,wash(pink,0.6f),2);
    flower(g,408,29,8,peach,0.3f);
    label(g,translate(language,u8"语言"),{594,15,86,44},15,muted,true);
    plate(g,{column,91,rackWidth,50},18,white,rim,2);
    plate(g,{20,91,274,556},23);
    label(g,"ViPERDSP    /    SAKURA    " JucePlugin_VersionString, {644,649,395,27},
          12.5f,muted,true,Justification::centredRight);
    label(g,translate(language,u8"点击数值输入，双击控件复位"),{column+6,649,460,27},13.5f,muted,false,Justification::centredLeft);
}

struct History final : Component
{
    void push(float left,float right)
    {
        for (int c = 0; c < 2; ++c)
            data[c][cursor] = jlimit(0.0f,1.0f,(60.0f+Decibels::gainToDecibels(c ? right : left,-60.0f))/60.0f);
        cursor = (cursor+1)%count;
        repaint();
    }
    void paint(Graphics& g) override
    {
        label(g,tr(*this,u8"峰值轨迹"),{4,3,148,28},17,ink,true,Justification::centredLeft);
        label(g,"10 s",{195,3,40,28},14,muted,true);
        const Box graph(0,42,238,153);
        g.setColour(Colour(0xfff9f5ff));
        g.fillRoundedRectangle(graph,15);
        for (int i=0; i<=4; ++i)
        {
            const int y = 55+i*31;
            label(g,String(-15*i),{3,(float)y-9,29,18},12.5f,muted);
            g.setColour(rim);
            g.drawHorizontalLine(y,34,226);
        }
        for (int c=0; c<2; ++c)
        {
            auto color = c ? purple : pink;
            Path path;
            for (int i=0;i<count;++i)
            {
                const float x = 34.0f+i*192.0f/(count-1);
                const float y = 179-124*data[c][(cursor+i)%count];
                if (i==0) path.startNewSubPath(x,y); else path.lineTo(x,y);
            }
            line(g,path,color,1.8f);
            path.lineTo(226,179); path.lineTo(34,179); path.closeSubPath();
            g.setGradientFill(ColourGradient(color.withAlpha(0.28f),0,55,color.withAlpha(0.025f),0,180,false));
            g.fillPath(path);
            g.setColour(color);
            g.fillEllipse(9.0f+c*53,212,8,8);
            label(g,c ? "R" : "L",{19.0f+c*53,204,20,24},14,ink,true);
        }
        label(g,"dBFS",{172,204,57,24},13,muted,true);
    }
    static constexpr int count=250;
    int cursor=0;
    float data[2][count] {};
};

struct Meters final : Component
{
    void update(Processor& processor, History& history)
    {
        float samples[2] {};
        bool changed = false;
        for (int i = 0; i < 2; ++i)
        {
            const float peak = samples[i] = processor.peaks[i].exchange(0);
            const float now = std::max(Decibels::gainToDecibels(peak,-60.0f), db[i]-1.1f);
            changed |= now != db[i];
            db[i] = now;
        }
        history.push(samples[0],samples[1]);
        if (changed) repaint();
    }
    void paint(Graphics& g) override
    {
        label(g,tr(*this,u8"输出电平"),{0,0,100,24},16,ink,true,Justification::centredLeft);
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
        put(history,38,106,238,236);
        put(meters,41,356,232,82);
        put(blend,34,452,246,57);
        put(volume,34,521,246,57);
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
        const String names[] { u8"音色",u8"增强",u8"空间",u8"均衡",u8"动态",u8"输出" };
        const Icon glyphs[] { wave,sparkle,space,equaliser,pulse,headphones };
        for (int i = 0; i < 6; ++i)
        {
            auto* tab = tabs.add(new Action(names[i], [this,name=names[i],id=glyphs[i]](Graphics& g,Box b,bool over,bool active)
            {
                if (over || active)
                {
                    g.setColour(active ? pink : wash(pink));
                    g.fillRoundedRectangle(b.reduced(1),13);
                }
                const auto col = active ? white : over ? pink : muted;
                if (look.language == 0)
                {
                    icon(g,id,{25,9,22,22},col);
                    label(g,name,{49,0,49,40},17.5f,col,true);
                }
                else label(g,tr(*this,name),b,16.5f,col,true);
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
        add(1,psyOn,heart,{psyCut,psyIntensity,psyOriginal},psyOrder);
        add(1,spectrumOn,level,{spectrumFreq,exciter});
        add(1,analogOn,tube,{},analogMode,u8"切换模型后预热约 0.25 秒");
        add(2,fieldOn,space,{widen,centre,depth});
        add(2,diffOn,style::clock,{delayMs,diffWet,diffLP},diffSide);
        add(2,imageOn,layers,{lowWidth,midWidth,highWidth});
        add(2,cureOn,headphones,{},curePreset,u8"截止频率 / 反馈量");
        add(3,eqOn,equaliser,{eq31,eq62,eq125,eq250,eq500,eq1k,eq2k,eq4k,eq8k,eq16k});
        add(3,dynamicEqOn,pulse,{filterFreq,filterQ,filterGain,filterThreshold,filterAttack,filterRelease},filterType);
        add(4,fetOn,pulse,{fetThreshold,fetRatio,fetAttack,fetRelease});
        add(4,triOn,layers,{lowThreshold,midThreshold,highThreshold,triRatio});
        add(4,playOn,note,{playStrength,playMax,playLevel});
        add(4,lufsOn,level,{target,maxGain});
        add(5,systemOn,wave,{strength,sideLow,sideHigh});
        add(5,speakerOn,speaker,{},numKeys,u8"为小型扬声器调整频率响应");
        add(5,channelOn,headphones,{leftGain,rightGain});
        add(5,ceiling,shield,{ceiling});

        translateEditor();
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

    void translateEditor()
    {
        look.language = processor.language.load();
        languages.setSelectedId(look.language+1,dontSendNotification);
        languages.setTitle(tr(*this,u8"语言"));
        blend.refresh();
        volume.refresh();
        for (auto& page : pages)
            for (auto* card : page)
            {
                if (card->toggle) card->toggle->button.setTooltip(tr(*this,titleOf(card->key)));
                if (card->balance) card->balance->refresh();
                for (auto* knob : card->controls) knob->refresh();
            }
        repaint();
    }

    void timerCallback() override
    {
        meters.update(processor,history);
        const auto hz = processor.currentRate.load();
        if (look.language != processor.language.load()) translateEditor();
        if (rate != hz)
        {
            rate = hz;
            repaint(34,587,246,54);
        }
    }

    void paint(Graphics& g) override
    {
        drawBackdrop(g,look.language);
        g.setColour(rim);
        g.drawHorizontalLine(443,40,274);
        g.setColour(wash(purple,0.09f));
        g.fillRoundedRectangle(37,596,240,34,13);
        const bool valid = Processor::supportsRate(rate);
        icon(g,headphones,{53,604,18,18},valid ? purple : muted);
        String status = rate == 0 ? tr(*this,u8"等待音频设备") : String(rate) + " Hz   /   "
            + (valid ? String(Processor::latency) + " samples" : tr(*this,u8"原声直通"));
        label(g,status,{74,596,194,34},14,ink,true);
    }

    Look look;
    Processor& processor;
    History history;
    Meters meters;
    Switch global;
    Control blend, volume;
    ComboBox languages;
    int rate = 0;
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
