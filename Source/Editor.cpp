#include "Editor.h"
#include "ChannelCard.h"
#include "CompressionCards.h"
#include "EffectBrowser.h"
#include "Listening.h"
#include "OutputCard.h"
#include "PadCard.h"
#include "PresetMenu.h"
#include "Spectrum.h"
#include "TuningCompare.h"

namespace viperhost
{
using namespace ui;
namespace
{
constexpr int panelW = 1064, panelH = 680;
constexpr int column = 312, rackWidth = 732;

void drawMonitor(Graphics& g)
{
    const Box monitor(20,91,274,389);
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

    plate(g,{20,492,274,156},20);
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
        : processor(p), spectrum(p.spectrum), preview(p.auditionDry,false), mono(p.auditionMono,true),
          global(p.state,bypass,pink),
          blend(p.state,mix,purple), volume(p.state,output,pink), presets(p)
    {
        setOpaque(true);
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
        for (auto& reduction : processor.reductions) reduction.exchange(0);
        put(correlation,41,434,130,34);
        put(mono,181,435,95,32);
        route.setComponentID("signalPath");
        route.setBorderSize(BorderSize<int>(0));
        route.setJustificationType(Justification::centredLeft);
        put(route,58,502,84,32);
        put(preview,143,502,135,32);
        put(blend,34,537,246,49);
        put(volume,34,590,246,49);
        put(compare,20,650,274,29);
        compare.beforeChange = [this]{ finishEdits(); };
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
        for (int i=0; i<languageCount; ++i)
            languages.addItem(translate(i,"language.name"),i+1);
        languages.setComponentID("language");
        languages.onChange = [this]
        {
            const int locale = jlimit(0,languageCount-1,languages.getSelectedId()-1);
            if (processor.language.exchange(locale)!=locale) notifyHost();
            translateEditor();
        };
        const String names[] { "page.tone","page.bass","page.eq","page.space","page.compression","page.correction","page.output" };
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
        subTab(spacePage,"spaceField","page.soundstage",space);
        subTab(spacePage,"spaceHeadphones","page.headphones",headphones);
        subTab(compressionPage,"compressionFet","effect.fetOn",pulse);
        subTab(compressionPage,"compressionBands","effect.triOn",layers);

        auto place = [this](Page page, Card* card, Rectangle<int> bounds, int section=0)
        {
            addChildComponent(pages[page].cards[section].add(card));
            card->setBounds(bounds);
            browser.add(*card,page,section);
            if (auto* file = dynamic_cast<CorrectionCard*>(card))
                file->onFileChanged = [this]{ notifyHost(); };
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
        vheCard = new Card(p.state,vheOn,headphones,pink,{},vheLevel,"file.supportedRates");
        place(spacePage,vheCard,{column,201,rackWidth,219},1);
        place(spacePage,new Card(p.state,cureOn,space,purple,{},curePreset,"hint.crossfeed"),
              {column,433,rackWidth,219},1);

        fet = new CompressionCard(p.state,fetKeys);
        split = new SplitCard(p.state);
        place(compressionPage,fet,{column,201,rackWidth,451});
        place(compressionPage,split,{column,201,rackWidth,451},1);

        place(correctionPage,new CorrectionCard(p.state,p.correction,irOn),{column,157,rackWidth,206});
        place(correctionPage,new CorrectionCard(p.state,p.correction,ddcOn),{column,376,rackWidth,167});
        place(correctionPage,new Card(p.state,speakerOn,speaker,purple,{},numKeys,"hint.speaker"),
              {column,556,rackWidth,96});

        add(outputPage,playOn,note,{playStrength,playMax,playLevel});
        add(outputPage,lufsOn,level,{target,maxGain},lufsSpeed);
        place(outputPage,new ChannelCard(p.state),grid(2));
        outputCard = new OutputCard(p.state);
        place(outputPage,outputCard,grid(3));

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

    void notifyHost()
    {
        processor.updateHostDisplay(AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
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
        label(g,tr(*this,"file.drop")+"   ·   "+tr(*this,titleOf(dropping->key)),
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
        refreshHint();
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
        languages.setTitle(tr(*this,"language.title"));
        presets.translateControl();
        compare.refresh();
        spectrum.translateControl();
        global.button.setTitle(tr(*this,"master.bypass"));
        global.button.setTooltip(tr(*this,"hint.bypass"));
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
        mono.translateControl();
        correlation.translateControl();
        updateMonitoring(true);
        meters.translateControl();
        blend.translateControl();
        volume.translateControl();
        for (auto& page : pages)
        {
            for (auto* tab : page.subTabs) tab->setTitle(tr(*this,tab->getName()));
            for (auto& section : page.cards)
                for (auto* card : section) card->translateControls();
        }
        browser.update(true);
        refreshHint();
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
        compare.update();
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
        const bool wet = updateMonitoring(false);
        outputCard->update(processor.reductions,wet);
        refreshHint();
    }

    bool updateMonitoring(bool translate)
    {
        const bool stereo = processor.getTotalNumOutputChannels()==2;
        correlation.update(stereo ? spectrum.correlation() : std::nullopt);
        const bool host = processor.hostBypassed.load();
        const bool bypassed = global.button.getToggleState();
        const bool dry = blend.slider.getValue()==0;
        const bool online = Processor::supportsRate(rate);
        const bool wet = online && !host && !bypassed && !dry;
        const bool canListen = wet && !processor.isNonRealtime();
        if (canListen!=preview.isEnabled()) setAvailable(preview,canListen);
        if ((canListen && stereo)!=mono.isEnabled()) setAvailable(mono,canListen && stereo);
        const bool audition = processor.auditionDry.load();
        // The bypass and listen buttons already show their pressed states.
        // Use the master heading only for a routing constraint outside them.
        const String key = rate==0 ? "path.idle" : !online ? "path.rate" : host ? "path.host"
                         : dry && !bypassed ? "path.dry" : "master.title";
        const bool externalDry = key!="master.title" || audition;
        if (!translate && key==signalPath && global.dryRoute==externalDry) return wet && !audition;
        signalPath = key;
        const bool normal = key=="master.title";
        const auto text = tr(*this,key);
        route.setText(text,dontSendNotification);
        route.setTitle(text);
        route.setFont(font(normal ? 18.5f : 14.5f,true));
        route.setColour(Label::textColourId,normal ? ink : accentText(peach));
        global.dryRoute = externalDry;
        global.button.setDescription(audition ? tr(*this,"preview.active") : normal ? tr(*this,"hint.bypass") : text);
        global.button.repaint();
        repaint(34,502,109,32);
        return wet && !audition;
    }

    void refreshHint()
    {
        String current;
        if (auto* edit = dynamic_cast<TextEditor*>(Component::getCurrentlyFocusedComponent()); edit && isParentOf(edit))
            if (const auto* label = edit->findParentComponentOfClass<NumericLabel>())
            {
                if (!label->parse(edit->getText())) current = tr(*this,"input.invalid");
                if (const auto* c = label->findParentComponentOfClass<Control>())
                    current += (current.isEmpty() ? String() : String("    ")) + c->editHint;
            }
        if (current.isEmpty()) current = presets.notice();
        if (current.isEmpty()) current = tr(*this,hint());
        if (current != lastHint)
        {
            lastHint = current;
            repaint(column,650,rackWidth,30);
        }
    }

    String hint() const
    {
        if (compare.isMouseOver(true) || (compare.hasKeyboardFocus(true) && !isMouseOver(true))) return compare.hint();
        if (presets.isMouseOver(true)) return PresetMenu::hint;
        if (browser.isVisible())
        {
            const auto* over = Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
            for (const auto* item : browser.entries)
                if (over==&item->jump || item->jump.hasKeyboardFocus(false)) return item->hint();
            return "overview.navigation";
        }
        if (processor.auditionDry.load()) return "preview.releaseHint";
        if (processor.auditionMono.load()) return "mono.hint";
        if (Desktop::getInstance().getMainMouseSource().getComponentUnderMouse()==&correlation)
            return "phase.hint";
        if (rate && !Processor::supportsRate(rate)) return "hint.unsupportedRate";
        if (Desktop::getInstance().getMainMouseSource().getComponentUnderMouse()==&meters)
            return meters.held[0]>0 || meters.held[1]>0 ? "meter.overloadHint"
                                                      : "meter.hint";
        if (processor.hostBypassed.load()) return "hint.hostBypass";
        if (global.button.getToggleState()) return "hint.bypassed";
        if (blend.slider.getValue()==0) return "hint.dryOnly";

        // Use the existing footer for help, including when an inactive
        // setting can still be prepared. Keep it local to this editor.
        const auto mouse = Desktop::getInstance().getMainMouseSource();
        const auto* over = mouse.getComponentUnderMouse();
        if (over && isParentOf(over))
        {
            if (over==&outputCard->meter) return "limiter.hint";
            if (over==outputCard || over->findParentComponentOfClass<OutputCard>()) return "help.ceiling";
            if (over==&preview) return "preview.hint";
            if (over==&mono) return processor.getTotalNumOutputChannels()==2 ? "mono.hint" : "mono.single";
            if (over==&browser.launch) return "overview.countHint";
            const auto* parent = over->findParentComponentOfClass<Card>();
            if (parent && parent->toggle && over==&parent->toggle->button)
            {
                if (parent->toggle->button.getToggleState())
                    if (auto reason=parent->inactiveReason(); reason.isNotEmpty()) return reason;
                if (const auto help = effectHelp(parent->key); help.isNotEmpty()) return help;
            }
            if (over==&spectrum) return "spectrum.pinHint";
            if (spectrum.isParentOf(over)) return spectrum.referenceHint();
            if (over==&global.button) return "hint.bypass";
            const auto* c = over->findParentComponentOfClass<Control>();
            if (c && c->inactiveHint.isNotEmpty()) return c->inactiveHint;
            if (const auto* sw=over->findParentComponentOfClass<Switch>(); sw && sw->inactiveHint.isNotEmpty())
                return sw->inactiveHint;
            if (mouse.isDragging() && (c || dynamic_cast<const XYPad*>(over) || over==&graphicCard->graph
                                      || over==&dynamicCard->plot || dynamic_cast<const CrossoverPlot*>(over)
                                      || over==fet->graph.get()))
            {
                if (parent && parent->findParentComponentOfClass<SplitCard>() && !split->toggle->button.getToggleState())
                    return "hint.bandSwitches";
                if (parent && parent->toggle && !parent->toggle->button.getToggleState())
                    return "hint.enableEffect";
            }
            if (c)
            {
                if (!c->isEnabled()) return "hint.subwoofer";
                if (c->key==pan) return "hint.balance";
                if (c->key==leftGain || c->key==rightGain) return "hint.linkedGains";
                if (c->key==diffLP) return "hint.lowPass";
                if (c->key==irCross) return "hint.crossMix";
                return "hint.adjustValue";
            }
            if (over==&dynamicCard->plot) return "eq.dragHint";
            if (over==&graphicCard->graph) return "hint.graphicEq";
            if (over==&split->graph) return "hint.crossover";
            if (over==&split->independent.button) return "hint.linkedRatios";
            if (const auto* xy=dynamic_cast<const XYPad*>(over); xy && !xy->horizontal.isEnabled())
                return "hint.subwoofer";
        }
        if (currentPage==eqPage && dynamicCard->isVisible() && dynamicCard->toggle->button.getToggleState())
            if (auto reason=dynamicCard->inactiveReason(); reason.isNotEmpty()) return reason;
        if (currentPage==eqPage) return "hint.eq";
        if (currentPage==tonePage || currentPage==bassPage)
            return "hint.pad";
        if (currentPage==spacePage)
            return pages[spacePage].selected ? "hint.headphones"
                                             : "hint.imager";
        if (currentPage==compressionPage)
        {
            if (!pages[compressionPage].selected)
                return fet->graph->ratioAvailable() ? "hint.thresholdRatio"
                                                    : "hint.threshold";
            if (split->toggle->button.getToggleState())
            {
                if (auto reason=split->inactiveReason(); reason.isNotEmpty()) return reason;
                return "hint.activeBands";
            }
            return "hint.bandSwitches";
        }
        if (currentPage==correctionPage) return "hint.dropFile";
        return "hint.linkedGains";
    }

    void paint(Graphics& g) override
    {
        // The live displays sit entirely within the opaque monitor.
        // There is no need to lay out the toolbar and footer at 25 Hz.
        if (Rectangle<int>(34,102,246,368).contains(g.getClipBounds()))
            return drawMonitor(g);
        drawBackdrop(g,look.language,lastHint);
        icon(g,signalPath=="master.title" ? equaliser : headphones,{34,508,20,20},
             signalPath=="master.title" ? purple : accentText(peach));
        const bool valid = Processor::supportsRate(rate);
        if (!rate)
            label(g,tr(*this,"device.waiting"),{270,15,145,44},15,muted,true,Justification::centredLeft);
        else
        {
            label(g,String(rate)+" Hz",{270,13,145,25},16,ink,true,Justification::centredLeft);
            const auto delay = String(Processor::latency)+" "+tr(*this,"device.samples")+String(u8" · ")
                             + String(1000.0 * Processor::latency/rate,2)+" ms";
            label(g,valid ? delay : tr(*this,"device.dryOnly"),{270,36,145,23},13.5f,
                  valid ? muted : solid(pink),false,Justification::centredLeft);
        }
    }

    Look look;
    Processor& processor;
    Spectrum spectrum;
    Meters meters;
    CorrelationMeter correlation;
    ListenButton preview,mono;
    Label route;
    String signalPath;
    Switch global;
    Control blend, volume;
    TuningCompare compare { processor };
    PresetMenu presets;
    ComboBox languages;
    int rate = 0, currentPage = tonePage;
    unsigned fileRevision = 0;
    String lastHint;
    OwnedArray<Action> tabs;
    PageContent pages[pageCount];
    Card* vheCard = nullptr;
    OutputCard* outputCard = nullptr;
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
    setOpaque(true);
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
