// Exercise the actual editor with generated input. No system audio device or
// user settings are needed, even when the editor is attached to a native peer.
void listeningTests(bool screenshots, bool nativeWindow)
{
    Processor fx;
    fx.prepareToPlay(48000,512);
    std::unique_ptr<AudioProcessorEditor> editor(fx.createEditorIfNeeded());
    if (nativeWindow)
    {
        editor->setName("ViPER4Host - UI test");
        editor->addToDesktop(ComponentPeer::windowIsTemporary);
    }
    editor->setVisible(true);
    if (nativeWindow) check(editor->isShowing() && editor->getPeer(),"No editor peer");

    monitorTests(fx,*editor,screenshots);
    auto& panel = *editor->getChildComponent(0);
    auto& ab = *dynamic_cast<ui::TuningCompare*>(find(panel,"tuningCompare"));
    auto& browser = *dynamic_cast<ui::EffectBrowser*>(find(panel,"effectBrowser"));
    auto& preview = *dynamic_cast<ui::ListenButton*>(find(panel,"dryPreview"));
    auto& meters = *dynamic_cast<ui::Meters*>(find(panel,"outputPeak"));
    auto& langs = *dynamic_cast<ComboBox*>(find(panel,"language"));
    auto* presets = dynamic_cast<Button*>(find(panel,"presets"));
    check(presets && presets->onClick,"Missing preset menu");
    auto& zoom = *dynamic_cast<Button*>(find(panel,"zoomGraphic"));
    auto fits = [](String s,float height,int w,bool bold=true)
    {
        check(GlyphArrangement::getStringWidth(style::font(height,bold),s) <= w+0.5f,
            "Review label clipped: "+s+" / "+String(w));
    };
    auto accessible = [&](Component& c)
    {
        auto centre = editor->getLocalPoint(&c,c.getLocalBounds().getCentre());
        check(editor->getComponentAt(centre)==&c,"Obscured "+c.getComponentID());
    };
    check(browser.entries.size()==25 && browser.count==0,"Unexpected initial effect count");
    {
        const auto original = fx.readValues();
        ab.capture.onClick();
        check(ab.other && ab.b.getToggleState() && original==fx.readValues(),"A/B capture edited sound");
        setValue(fx.state,eq31_7,3.5f);
        setValue(fx.state,bassGain,1.5f);
        setValue(fx.state,output,-3);
        setValue(fx.state,ceiling,-2);
        setValue(fx.state,mix,75);
        setValue(fx.state,bypass,1);
        const auto changed = fx.readValues();
        GestureCount bass(*fx.state.getParameter("bassGain")), master(*fx.state.getParameter("output"));
        ab.a.onClick();
        ab.a.onClick();
        auto expected = original;
        for (auto k : {mix,bypass,output,ceiling}) expected[k]=changed[k];
        check(expected==fx.readValues() && bass.complete(1) && master.complete(0),"A/B shared controls or gestures");
        setValue(fx.state,room,66);
        ab.b.onClick();
        check(changed==fx.readValues() && bass.complete(2),"Return to B");
        ab.a.onClick();
        check(fx.readValues()[room]==66 && bass.complete(3),"Lost A edits");
        ab.finish.onClick();
        check(!ab.other && fx.readValues()[room]==66,"End A/B changed audio");
        ab.capture.onClick();
        fx.restoreDefaults();
        ab.a.onClick();
        check(!ab.other && fx.readValues()==original,"Stale A/B after reset");
        std::cout<<"A/B capture, independent edits, host gestures, shared master and invalidation passed"<<std::endl;
    }
    for (auto* entry : browser.entries)
        check(ui::effectHelp(entry->card.key).isNotEmpty(),"Missing effect help for "+entry->jump.getComponentID());
    setValue(fx.state,clarityOn,1);
    setValue(fx.state,bassOn,1);
    setValue(fx.state,irOn,1);
    setValue(fx.state,ddcOn,1);
    setValue(fx.state,vheOn,1);
    const auto saved = fx.readValues();
    previewAudio(fx);
    for (int lang : {1,2,3})
    {
        langs.setSelectedId(lang,sendNotificationSync);
        fits(style::tr(panel,"master.title"),18.5f,72);
        for (auto key : {"ab.start","ab.end"}) fits(style::tr(panel,key),13.5f,130);
        for (auto key : {"ab.startHint","ab.swapHint","ab.endHint"}) fits(style::tr(panel,key),13.5f,720,false);
        for (auto key : {"path.host","path.dry","path.idle","path.rate"})
            fits(style::tr(panel,key),14.5f,84);
        fits(style::tr(panel,"path.bypassOff"),14.5f,79);
        fits(style::tr(panel,"phase.title"),13.5f,85);
        fits("-1.00",14,48);
        for (auto key : {"mono.hold","mono.active"}) fits(style::tr(panel,key),13.5f,91);
        for (auto key : {"mono.hint","phase.hint"}) fits(style::tr(panel,key),13.5f,720,false);
        fits(preview.getTitle(),13.5f,preview.getWidth()-27);
        fits(style::tr(panel,"preview.active"),13.5f,preview.getWidth()-27);
        fits(browser.launch.getTitle(),15,browser.launch.getWidth()-84);
        check(presets->getTitle().startsWith(style::tr(panel,"preset.title")),"Untranslated preset menu");
        fits(style::tr(panel,"preset.untitled"),15,presets->getWidth()-89);
        fits(langs.getText(),16,langs.getWidth()-68);
        fits(style::tr(panel,"master.bypassed"),16,find(panel,"bypass")->getWidth()-48);
        fits(style::tr(panel,"device.waiting"),15,145);
        fits("256 "+style::tr(panel,"device.samples")+String(u8" · 5.80 ms"),13.5f,145,false);
        for (auto key : {"meter.peak","meter.over"}) fits(style::tr(panel,key)+"  /  dBFS",13,112);
        check(preview.getTitle()==style::tr(panel,"preview.hold"),"Untranslated preview");
        for (int width : {798,1064,1596})
        {
            editor->setSize(width,width*680/1064);
            check(editor->getWidth()==width && editor->getHeight()==width*680/1064,"Peer resized editor");
            accessible(preview);
            accessible(ab.capture);
            ab.capture.onClick();
            accessible(ab.a);
            accessible(ab.b);
            accessible(ab.finish);
            if (screenshots && width==1064) snapshot(*editor,"tuning-"+String(lang)+".png");
            ab.finish.onClick();
            accessible(*find(panel,"monoPreview"));
            accessible(*find(panel,"correlation"));
            accessible(meters);
            accessible(browser.launch);
            accessible(*presets);
            accessible(*find(panel,"previousPreset"));
            accessible(*find(panel,"nextPreset"));
            browser.launch.onClick();
            check(browser.isVisible() && browser.count==5 && browser.blocked==2,"Missing file status");
            for (auto* e : browser.entries)
            {
                accessible(e->jump);
                check(browser.getLocalBounds().contains(e->jump.getBounds()),"Browser overflow");
                fits(e->jump.getTitle(),15,e->jump.getWidth()-53);
                fits(e->jump.getTooltip(),13.5f,720,false);
                check(e->jump.getTooltip().isNotEmpty(),"Missing effect hint");
                for (auto* other : browser.entries)
                    check(e==other || !e->jump.getBounds().intersects(other->jump.getBounds()),"Browser overlap");
            }
            if (screenshots) snapshot(*editor,"overview-"+String(lang)+"-"+String(width)+".png");
            check(panel.keyPressed(KeyPress(KeyPress::escapeKey)) && !browser.isVisible(),"Esc from overview");
            for (auto* e : browser.entries)
            {
                browser.launch.onClick();
                e->jump.onClick();
                check(!browser.isVisible() && e->card.isVisible(),"Jump failed "+e->jump.getTitle());
                if (e->card.toggle) accessible(e->card.toggle->button);
                check(fx.readValues()==saved,"Navigation edited "+e->jump.getTitle());
            }
        }
    }
    editor->setSize(1064,680);
    langs.setSelectedId(1,sendNotificationSync);
    if (nativeWindow)
    {
        for (int lang : {2,3,1})
        {
            langs.setSelectedId(lang,sendNotificationSync);
            for (const auto& view : editorViews)
            {
                selectView(fx,panel,view);
                layoutTests(panel);
                snapshot(*editor,"native-"+String(lang)+"-"+String(view.page)+view.suffix+".png");
            }
        }
        check(fx.readValues()==saved,"Native views changed sound");
    }
    zoom.setToggleState(true,sendNotificationSync);
    browser.launch.onClick();
    dynamic_cast<Button*>(find(panel,"jump-dynamicEqOn"))->onClick();
    check(!zoom.getToggleState() && find(panel,"dynamicEqOn")->getParentComponent()->getParentComponent()->isVisible(),
          "Zoom hid the requested EQ");
    check(fx.readValues()==saved,"Zoom routing changed parameters");
    fx.prepareToPlay(96000,512);
    previewAudio(fx);
    browser.launch.onClick();
    check(browser.blocked==3,"Unavailable VHE counted as ready");
    browser.launch.onClick();

    defaults(fx.state);
    fx.prepareToPlay(48000,512);
    setValue(fx.state,output,-12);
    fx.reset();
    previewAudio(fx);
    MidiBuffer midi;
    AudioBuffer<float> samples(2,944);
    auto render = [&](float input=0.125f)
    {
        for (int c=0;c<2;++c) std::fill_n(samples.getWritePointer(c),samples.getNumSamples(),input);
        fx.processBlock(samples,midi);
        return samples.getSample(0,samples.getNumSamples()-1);
    };
    const float wet = 0.125f*Decibels::decibelsToGain(-12.0f);
    auto close = [](float a,float b){return std::abs(a-b)<0.00001f;};
    check(close(render(),wet),"Preview baseline");
    MemoryBlock before,after;
    fx.getStateInformation(before);
    const auto values = fx.readValues();
    const auto down = pointerAt(preview,{14,14});
    const auto up = pointerAt(preview,{14,14},0);
    preview.mouseDown(down);
    check(fx.auditionDry.load() && close(render(),0.125f),"Hold did not reach dry");
    for (int i=0; i<720; ++i)
        check(close(samples.getSample(0,i),wet+(0.125f-wet)*(i+1)/720.0f),"Discontinuous dry transition");
    fx.getStateInformation(after);
    check(values==fx.readValues() && before==after,"Audition altered saved state");
    if (screenshots)
    {
        previewAudio(fx);
        snapshot(*editor,"audition.png");
    }
    setValue(fx.state,mix,50);
    setValue(fx.state,output,-6);
    check(close(render(),0.125f),"Automation interrupted hold");
    preview.mouseUp(up);
    const float mixed = 0.0625f*(1+Decibels::decibelsToGain(-6.0f));
    check(!fx.auditionDry.load() && close(render(),mixed),"Release lost automation");
    preview.mouseDown(down);
    render();
    preview.mouseUp(up);
    samples.setSize(2,64,false,false,true);
    check(!close(render(),mixed),"Preview release skipped the live fade");
    fx.setNonRealtime(true);
    render();
    check(close(samples.getSample(0,0),mixed),"Offline export included preview release");
    fx.setNonRealtime(false);
    samples.setSize(2,944,false,false,true);
    preview.mouseDown(down);
    check(close(render(),0.125f),"Preview before offline render");
    fx.setNonRealtime(true);
    check(close(render(),mixed) && close(samples.getSample(0,0),mixed),"Offline render used editor audition");
    fx.setNonRealtime(false);
    preview.focusLost(Component::focusChangedDirectly);
    check(!fx.auditionDry.load(),"Lost focus left dry latched");
    check(preview.keyPressed(KeyPress(KeyPress::spaceKey)) && fx.auditionDry.load(),"Space preview");
    check(preview.keyPressed(KeyPress(KeyPress::escapeKey)) && !fx.auditionDry.load(),"Escape preview");
    preview.mouseDown(down);
    setValue(fx.state,bypass,1);
    previewAudio(fx);
    check(!preview.isEnabled() && !fx.auditionDry.load(),"Preview stuck while bypassed");
    render(1.2f);
    meters.update(fx.peaks);
    check(meters.held[0]>1 && meters.held[1]>1,"Dry overload not captured");
    for (int i=0; i<80; ++i) meters.update(fx.peaks);
    check(meters.db[0]<=-60 && meters.held[0]>1,"Peak hold decayed");
    if (screenshots) snapshot(*editor,"overload.png");
    meters.onClick();
    check(meters.held[0]==-60 && meters.held[1]==-60,"Peak reset");
    setValue(fx.state,bypass,0);
    setValue(fx.state,mix,0);
    previewAudio(fx);
    check(!preview.isEnabled(),"Dry mix still offers preview");
    setValue(fx.state,mix,100);
    previewAudio(fx);
    preview.mouseDown(down);
    check(fx.auditionDry.load(),"Preview did not rearm");
    editor.reset();
    check(!fx.auditionDry.load(),"Closing editor left dry latched");
    fx.releaseResources();
    std::cout<<"25 effect routes at 3 sizes in 3 languages, dry preview, automation and peak hold passed"
             << (nativeWindow ? " (native window)" : "") << std::endl;
}
