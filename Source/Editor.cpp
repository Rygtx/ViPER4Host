#include "Editor.h"
#include "ChannelCard.h"
#include "CompressionCards.h"
#include "EffectBrowser.h"
#include "Listening.h"
#include "PadCard.h"
#include "PresetMenu.h"
#include "Spectrum.h"

namespace viperhost
{
using namespace ui;
namespace
{
constexpr int panelW = 1064, panelH = 680;
constexpr int column = 312, rackWidth = 732;

void drawMonitor(Graphics& g)
{
    const Box monitor(20,91,274,349);
    g.setColour(ink.withAlpha(0.13f));
    g.fillRoundedRectangle(monitor.translated(0,3),20);
    g.setGradientFill(ColourGradient(monitorTop,monitor.getTopLeft(),monitorBottom,monitor.getBottomRight(),false));
    g.fillRoundedRectangle(monitor,20);
    g.setColour(white.withAlpha(0.14f));
    g.drawHorizontalLine(344,40,274);
}

void drawBackdrop(Graphics& g, int language, const String& hint)
{
    g.setGradientFill(ColourGradient(Colour(0xfffff1f6), 40,80, Colour(0xfff0edfc), 1024,665,false));
    g.fillAll();
    g.setColour(white);
    g.fillRect(0,0,panelW,74);
    g.setColour(rim);
    g.drawHorizontalLine(74,0,panelW);
    g.drawVerticalLine(256,21,53);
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
    plate(g,{column,91,rackWidth,50},17,white,rim,2);
    drawMonitor(g);

    plate(g,{20,454,274,194},20);
    icon(g,equaliser,{40,471,20,20},purple);
    label(g,translate(language,u8"主控"),{69,464,72,34},18.5f,ink,true,Justification::centredLeft);
    label(g,"ViPERDSP    /    ViPER4Host    " JucePlugin_VersionString, {20,650,274,27},13,muted,true);
    label(g,hint,{column+6,650,rackWidth-12,27},13.5f,muted,false,Justification::centredLeft);
}

}

struct Editor::Panel final : Component, FileDragAndDropTarget, private Timer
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
        : processor(p), spectrum(p.spectrum), preview(p.auditionDry), global(p.state,bypass,pink),
          blend(p.state,mix,purple), volume(p.state,output,pink), presets(p)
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
        for (auto& peak : processor.peaks) peak.exchange(0);
        put(preview,143,465,135,32);
        put(blend,34,508,246,55);
        put(volume,34,575,246,55);
        put(presets,421,15,188,44);
        presets.finishEdits = [this]{ finishEdits(); };
        put(browser.launch,615,15,150,44);
        put(languages,771,15,140,44);
        put(global,917,13,127,48);
        addChildComponent(browser);
        browser.setBounds(column,157,rackWidth,495);
        browser.launch.onClick = [this]
        {
            if (browser.isVisible()) showPage(currentPage);
            else
            {
                browser.update();
                showPage(currentPage,true);
            }
        };
        browser.navigate = [this](EffectBrowser::Entry& entry)
        {
            pages[entry.page].selected = entry.section;
            // A zoomed graph hides the other EQ. Uncover the requested one.
            if (entry.page==eqPage)
                for (auto* card : std::array<PlotCard*,2>{graphicCard,dynamicCard})
                    if (card!=&entry.card && card->zoom.getToggleState())
                    {
                        card->zoom.setToggleState(false,dontSendNotification);
                        card->updateZoomTitle();
                    }
            showPage(entry.page);
            highlighted = &entry.card;
            highlightTicks = 32;
            auto* target = entry.card.toggle ? static_cast<Component*>(&entry.card.toggle->button)
                                             : &entry.card.control(ceiling).slider;
            if (target->isShowing() && target->isEnabled()) target->grabKeyboardFocus();
            repaint(entry.card.getBounds());
        };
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
                if (pages[i].enabled(0) || pages[i].enabled(1))
                {
                    g.setColour(active ? white : pink);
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
                if (pages[page].enabled(index))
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
            browser.add(*card,page,section);
            if (card->toggle)
                card->toggle->button.onClick = [this,page,card]
                {
                    card->repaint();
                    browser.update();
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
        add(tonePage,analogOn,wave,{},analogMode);

        add(bassPage,bassOn,wave,{bassFreq,bassGain},bassMode);
        add(bassPage,monoOn,note,{monoFreq,monoGain},monoMode);
        add(bassPage,psyOn,heart,{psyCut,psyIntensity,psyOriginal},psyOrder);
        add(bassPage,systemOn,wave,{strength,xLow,yLow,yHigh,sideLow,sideHigh});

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

        fet = new CompressionCard(p.state,fetKeys);
        split = new SplitCard(p.state);
        place(compressionPage,fet,{column,201,rackWidth,451});
        place(compressionPage,split,{column,201,rackWidth,451},1);

        place(correctionPage,new CorrectionCard(p.state,p.correction,irOn),{column,157,rackWidth,206});
        place(correctionPage,new CorrectionCard(p.state,p.correction,ddcOn),{column,376,rackWidth,167});
        place(correctionPage,new Card(p.state,speakerOn,speaker,purple,{},numKeys,u8"为小型扬声器调整频率响应"),
              {column,556,rackWidth,96});

        add(outputPage,playOn,note,{playStrength,playMax,playLevel});
        add(outputPage,lufsOn,level,{target,maxGain},lufsSpeed);
        place(outputPage,new ChannelCard(p.state),grid(2));
        add(outputPage,ceiling,shield,{ceiling});

        browser.layout(tabs);
        translateEditor();
        showPage(tonePage);
        timerCallback();
        startTimerHz(25);
    }

    ~Panel() override
    {
        stopTimer();
        // An editor may close mid-drag while the host stays open.
        finishEdits();
        setLookAndFeel(nullptr);
    }

    void finishEdits()
    {
        blend.finishEdit();
        volume.finishEdit();
        for (auto* card : pages[currentPage].cards[pages[currentPage].selected]) card->finishAllEdits();
    }

    CorrectionCard* dropTarget(const StringArray& files) const
    {
        if (presets.library.isVisible()) return nullptr;
        for (auto* c : pages[correctionPage].cards[0])
            if (auto* card = dynamic_cast<CorrectionCard*>(c); card && card->isInterestedInFileDrag(files))
                return card;
        return nullptr;
    }
    bool isInterestedInFileDrag(const StringArray& files) override { return dropTarget(files)!=nullptr; }
    void fileDragEnter(const StringArray& files,int,int) override
    {
        dropping = dropTarget(files);
        repaint();
    }
    void fileDragExit(const StringArray&) override { dropping=nullptr; repaint(); }
    void filesDropped(const StringArray& files,int,int) override
    {
        fileDragExit(files);
        if (auto* target = dropTarget(files))
        {
            showPage(correctionPage);
            target->loadFile(File(files[0]));
        }
    }
    void paintOverChildren(Graphics& g) override
    {
        if (presets.library.isVisible()) return;
        if (highlighted)
        {
            g.setColour(solid(highlighted->colour).withAlpha(std::min(1.0f,highlightTicks/14.0f)));
            g.drawRoundedRectangle(highlighted->getBounds().toFloat().reduced(2).withTrimmedBottom(3),18,2);
        }
        if (!dropping) return;
        const Box b(column,157,rackWidth,491);
        plate(g,b,19,white.withAlpha(0.94f),dropping->colour,0);
        icon(g,dropping->symbol,b.withSizeKeepingCentre(48,48).translated(0,-31),dropping->colour);
        label(g,tr(*this,u8"松开载入文件")+"   ·   "+tr(*this,titleOf(dropping->key)),
              b.translated(0,24),18,accentText(dropping->colour),true);
    }

    void showPage(int index, bool overview=false)
    {
        if (highlighted) repaint(highlighted->getBounds());
        highlighted = nullptr;
        browser.setVisible(overview);
        browser.launch.setToggleState(overview,dontSendNotification);
        currentPage = index;
        repaint(column,652,rackWidth,28);
        for (int i = 0; i < tabs.size(); ++i)
        {
            tabs[i]->selectIn(tabs,i==index);
            if (overview) tabs[i]->setToggleState(false,dontSendNotification);
            auto& page = pages[i];
            for (int j=0; j<page.subTabs.size(); ++j)
            {
                page.subTabs[j]->selectIn(page.subTabs,j==page.selected);
                page.subTabs[j]->setVisible(i==index && !overview);
            }
            for (int j=0; j<2; ++j)
                for (auto* card : page.cards[j])
                {
                    const bool hidden = (card==graphicCard && dynamicCard->zoom.getToggleState())
                                     || (card==dynamicCard && graphicCard->zoom.getToggleState());
                    card->setVisible(!overview && i==index && j==page.selected && !hidden);
                }
        }
        const Rectangle<int> full {column,157,rackWidth,495};
        graphicCard->setBounds(graphicCard->zoom.getToggleState() ? full : full.withHeight(245));
        dynamicCard->setBounds(dynamicCard->zoom.getToggleState() ? full : full.withTop(410));
    }

    bool keyPressed(const KeyPress& key) override
    {
        if (key==KeyPress::escapeKey && browser.isVisible())
        {
            showPage(currentPage);
            if (browser.launch.isShowing()) browser.launch.grabKeyboardFocus();
            return true;
        }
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
        presets.translateControl();
        spectrum.setTitle(tr(*this,u8"实时频谱"));
        spectrum.setTooltip(tr(*this,u8"点击锁定，拖动换频点，再点一次或按 Esc 解锁"));
        global.button.setTitle(tr(*this,u8"旁路"));
        global.button.setTooltip(tr(*this,u8"切换原声与效果声，保留所有设置"));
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
        preview.translateControl();
        meters.translateControl();
        browser.update(true);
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
        if (highlighted)
        {
            if (--highlightTicks < 14) repaint(highlighted->getBounds());
            if (highlightTicks==0) highlighted = nullptr;
        }
        const auto hz = processor.currentRate.load();
        spectrum.update(hz);
        if (look.language != processor.language.load()) translateEditor();
        presets.update();
        const auto revision = processor.correction.revision.load();
        const bool filesChanged = rate != hz || revision != fileRevision;
        if (filesChanged)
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
            meters.clearHold();
            repaint(266,12,154,50);
        }
        meters.update(processor.peaks);
        browser.update();
        const bool canCompare = Processor::supportsRate(rate) && !global.button.getToggleState()
                              && blend.slider.getValue()>0 && !processor.isNonRealtime();
        if (canCompare != preview.isEnabled()) setAvailable(preview,canCompare);
        auto current = presets.notice();
        if (current.isEmpty()) current = tr(*this,hint());
        if (current != lastHint)
        {
            lastHint = current;
            repaint(column,650,rackWidth,30);
        }
    }

    String hint() const
    {
        if (presets.isMouseOver(true)) return PresetMenu::hint;
        if (auto* edit = dynamic_cast<TextEditor*>(Component::getCurrentlyFocusedComponent()); edit && isParentOf(edit))
            if (const auto* label = edit->findParentComponentOfClass<NumericLabel>())
                if (!parseValue(label->key,edit->getText(),InputRange::reject))
                    return u8"输入无效或超出范围，保留原值";
        if (browser.isVisible())
        {
            const auto* over = Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
            for (const auto* item : browser.entries)
                if (over==&item->jump || item->jump.hasKeyboardFocus(false)) return item->hint();
            return u8"点选模块定位，Esc 返回。实心点表示已开启，叹号表示该模块直通";
        }
        if (processor.auditionDry.load()) return u8"原声试听中，松开恢复当前设置";
        if (rate && !Processor::supportsRate(rate)) return u8"当前只播放原声，请使用 44.1–192 kHz 采样率";
        if (Desktop::getInstance().getMainMouseSource().getComponentUnderMouse()==&meters)
            return meters.held[0]>0 || meters.held[1]>0 ? u8"输出超过 0 dBFS，悬停查看峰值，点击电平表清除记录"
                                                      : u8"短线记录最高采样峰值，点击清除。超过 0 dBFS 时显示红色警告";
        if (global.button.getToggleState()) return u8"已旁路，点击右上角的「已旁路」恢复效果";
        if (blend.slider.getValue()==0) return u8"干湿比为 0%，向右拖动左侧干湿比试听效果";

        // Use the existing footer for help, including when an inactive
        // setting can still be prepared. Keep it local to this editor.
        const auto mouse = Desktop::getInstance().getMainMouseSource();
        const auto* over = mouse.getComponentUnderMouse();
        if (over && isParentOf(over))
        {
            if (over==&preview) return u8"按住鼠标或空格听原声，松开恢复。原声不经过增益和限幅器";
            if (over==&browser.launch) return u8"开关数量不含限幅器，点击查看各模块状态";
            if (const auto* card = over->findParentComponentOfClass<Card>(); card && card->toggle && over==&card->toggle->button)
                if (const auto help = effectHelp(card->key); help.isNotEmpty()) return help;
            if (over==&spectrum) return u8"点击锁定，拖动换频点，再点一次或按 Esc 解锁";
            if (over==&global.button) return u8"切换原声与效果声，保留所有设置";
            const auto* c = over->findParentComponentOfClass<Control>();
            if (c && c->inactiveHint.isNotEmpty()) return c->inactiveHint;
            if (const auto* sw=over->findParentComponentOfClass<Switch>(); sw && sw->inactiveHint.isNotEmpty())
                return sw->inactiveHint;
            if (mouse.isDragging() && (c || dynamic_cast<const XYPad*>(over) || over==&graphicCard->graph
                                      || over==&dynamicCard->plot || dynamic_cast<const CrossoverPlot*>(over)
                                      || over==fet->graph.get()))
            {
                const auto* card = over->findParentComponentOfClass<Card>();
                if (card && card->toggle && !card->toggle->button.getToggleState())
                    return u8"已调整参数，打开卡片右上角的开关试听";
            }
            if (c)
            {
                if (!c->isEnabled()) return u8"超低音模式下频率固定，上下拖动调整强度";
                if (c->key==pan) return u8"向左或向右调整声像，双击滑杆回到中央";
                if (c->key==leftGain || c->key==rightGain) return u8"开启联动后，调整任一声道即可同步改变左右增益";
                if (c->key==diffLP) return u8"输入 0 可关闭低通滤波";
                if (c->key==irCross) return u8"0% 保持原声道，50% 混合，100% 交换左右";
                return u8"上下拖动数值调节，Shift 微调，点击输入，双击控件复位";
            }
            if (over==&dynamicCard->plot) return u8"拖动调节频率和增益，滚轮调节 Q 值或斜率，双击复位频率和增益";
            if (over==&graphicCard->graph) return u8"点击选段，拖点调单段，从空白处拖动绘制曲线";
            if (over==&split->graph) return u8"拖动分界调分频，点击色块编辑该段";
            if (over==&split->independent.button) return u8"关闭时各段共用压缩比";
            if (const auto* xy=dynamic_cast<const XYPad*>(over); xy && !xy->horizontal.isEnabled())
                return u8"超低音模式下频率固定，上下拖动调整强度";
        }
        if (currentPage==eqPage) return u8"滚轮调增益或 Q 值，Shift 拖动微调，双击节点复位";
        if (currentPage==tonePage || currentPage==bassPage)
            return u8"横向调 X，纵向调 Y，Shift 拖动微调，点击数值输入";
        if (currentPage==spacePage)
            return pages[spacePage].selected ? u8"点选环绕等级或串音预设，打开对应开关试听"
                                             : u8"上下拖动调宽度，左右拖动分界调分频";
        if (currentPage==compressionPage)
        {
            if (!pages[compressionPage].selected)
                return fet->graph->ratioAvailable() ? u8"左右拖动粉色点调阈值，上下拖动紫色点调压缩比"
                                                    : u8"左右拖动粉色点调整阈值";
            if (split->toggle->button.getToggleState())
            {
                for (int i=0; i<split->picker.count; ++i)
                    if (split->picker.isOn(i)) return u8"圆点表示该段压缩已开启，点击色块编辑该段";
                return u8"各段均已关闭，选中频段后打开下方右侧的开关启用压缩";
            }
            return u8"上方开关控制多段压缩，下方开关控制选中的频段";
        }
        if (currentPage==correctionPage) return u8"把文件拖到任意页面，打开对应开关试听";
        return u8"开启联动后，调整任一声道即可同步改变左右增益";
    }

    void paint(Graphics& g) override
    {
        // Both live components sit entirely within the opaque monitor.
        // There is no need to lay out the toolbar and footer at 25 Hz.
        if (Rectangle<int>(34,102,246,333).contains(g.getClipBounds()))
            return drawMonitor(g);
        drawBackdrop(g,look.language,lastHint);
        const bool valid = Processor::supportsRate(rate);
        if (!rate)
            label(g,tr(*this,u8"等待音频设备"),{270,15,145,44},15,muted,true,Justification::centredLeft);
        else
        {
            label(g,String(rate)+" Hz",{270,13,145,25},16,ink,true,Justification::centredLeft);
            const auto delay = String(Processor::latency)+" samples "+String(u8"·")+" "
                             + String(1000.0 * Processor::latency/rate,2)+" ms";
            label(g,valid ? delay : tr(*this,u8"原声直通"),{270,36,145,23},13.5f,
                  valid ? muted : solid(pink),false,Justification::centredLeft);
        }
    }

    Look look;
    Processor& processor;
    Spectrum spectrum;
    Meters meters;
    DryPreview preview;
    Switch global;
    Control blend, volume;
    PresetMenu presets;
    ComboBox languages;
    int rate = 0, currentPage = tonePage;
    unsigned fileRevision = 0;
    String lastHint;
    OwnedArray<Action> tabs;
    PageContent pages[pageCount];
    Card* vheCard = nullptr;
    GraphicCard* graphicCard = nullptr;
    DynamicCard* dynamicCard = nullptr;
    CompressionCard* fet = nullptr;
    SplitCard* split = nullptr;
    CorrectionCard* dropping = nullptr;
    EffectBrowser browser;
    Card* highlighted = nullptr;
    int highlightTicks = 0;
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
