// Deliberately put a tone between bins, where a raw Hann FFT can read
// about 1.42 dB low. Measure the highest displayed column, not raw bins.
void spectrumAccuracyTests()
{
    SpectrumTap tap;
    auto plot = std::make_unique<ui::Spectrum>(tap);
    double worst = 0;
    for (int rate : {44100,48000,96000,192000})
    {
        const int n = rate>96000 ? 32768 : rate>48000 ? 16384 : 8192;
        AudioBuffer<float> input(2,n);
        for (double offset : {0.0,0.1,0.25,0.4,0.5})
        {
            tap.reset();
            for (int ch=0; ch<2; ++ch)
                for (int i=0; i<n; ++i)
                    input.setSample(ch,i,(float)(0.25*std::sin(MathConstants<double>::twoPi*i*((ch ? 1111 : 17)+offset)/n)));
            tap.push(input);
            plot->update(rate);
            for (int ch=0; ch<2; ++ch)
            {
                float peak = ui::Spectrum::floorDb;
                for (int i=0; i<=ui::Spectrum::width; ++i) peak=std::max(peak,plot->levelAt(ch,i));
                worst = std::max(worst,std::abs(peak-Decibels::gainToDecibels(0.25)));
            }
        }
    }
    std::cout << "Hann off-bin peak error, worst of 40 tones: " << worst << " dB" << std::endl;
    check(worst<0.01,"Off-bin amplitude");
}

void stereoMonitorTests()
{
    Processor fx;
    const auto untouched = fx.readValues();
    MidiBuffer midi;
    for (int rate : {44100,48000,96000,192000})
    {
        fx.prepareToPlay(rate,97);
        const int ramp = int(rate*0.015);
        const auto render = [&](int n,bool host=false)
        {
            AudioBuffer<float> block(2,n);
            std::fill_n(block.getWritePointer(0),n,0.375f);
            std::fill_n(block.getWritePointer(1),n,-0.125f);
            if (host) fx.processBlockBypassed(block,midi);
            else fx.processBlock(block,midi);
            return block;
        };
        render(Processor::latency);
        for (bool hold : {true,false})
        {
            fx.auditionMono.store(hold);
            for (int offset=0;offset<ramp+97;offset+=97)
            {
                const auto data=render(97);
                for (int j=0;j<97;++j)
                {
                    const auto t=std::min(1.0f,float(offset+j+1)/ramp);
                    const float side=0.25f*(hold ? 1.0f-t : t);
                    check(std::abs(data.getSample(0,j)-(0.125f+side))<0.00002f
                       && std::abs(data.getSample(1,j)-(0.125f-side))<0.00002f,
                          "Mono fade or stereo restoration at "+String(rate));
                }
            }
        }
        fx.auditionMono.store(true);
        render(ramp/2);
        fx.setNonRealtime(true);
        check(render(1).getSample(0,0)==0.375f,"Live mono fade leaked into offline bounce");
        fx.setNonRealtime(false);
        render(ramp);
        check(render(1,true).getSample(1,0)==-0.125f,"Mono preview changed host bypass");
        fx.auditionMono.store(false);
        check(fx.readValues()==untouched && !fx.presetStatus().modified,"Mono wrote parameters");

        SpectrumTap tap;
        ui::Spectrum plot(tap);
        const int n=rate>96000 ? 32768 : rate>48000 ? 16384 : 8192;
        AudioBuffer<float> input(2,n);
        auto feed = [&](float mid,float side)
        {
            for (int j=0;j<n;++j)
            {
                const auto angle = MathConstants<double>::twoPi*j/64;
                input.setSample(0,j,float(0.1+0.3*std::sin(angle)));
                input.setSample(1,j,float(-0.2+mid*std::sin(angle)+side*std::cos(angle)));
            }
            tap.push(input);
            plot.update(rate);
            return plot.correlation().value_or(10);
        };
        check(std::abs(feed(0.1f,0)-1)<1e-5f && std::abs(feed(-0.6f,0)+1)<1e-5f
           && std::abs(feed(0,0.3f))<1e-5f && std::abs(feed(0.3f,0.4f)-0.6f)<1e-5f,
              "Stereo phase, polarity, DC or level sensitivity");
        check(feed(0,0)==10 && feed(0.00001f,0)==10,"Correlation without signal");
        feed(0.1f,0);
        for (int i=0;i<3;++i) plot.update(rate);
        check(!plot.correlation(),"Stale phase on transport pause");
    }
    std::cout<<"Stereo correlation, mono ramps, host bypass and offline isolation at four rates passed"<<std::endl;
}

void monitorTests(Processor& fx, Component& editor, bool screenshots)
{
    auto& plot = *dynamic_cast<ui::Spectrum*>(find(editor,"outputSpectrum"));
    auto& ref = *dynamic_cast<Button*>(find(editor,"spectrumReference"));
    auto& outputCard = *dynamic_cast<ui::OutputCard*>(find(editor,"ceiling")->findParentComponentOfClass<ui::Card>());
    auto& browser = *dynamic_cast<ui::EffectBrowser*>(find(editor,"effectBrowser"));
    auto& preview = *dynamic_cast<ui::ListenButton*>(find(editor,"dryPreview"));
    auto& mono = *dynamic_cast<ui::ListenButton*>(find(editor,"monoPreview"));
    auto& path = *dynamic_cast<Label*>(find(editor,"signalPath"));
    auto& phase = *dynamic_cast<ui::CorrelationMeter*>(find(editor,"correlation"));
    auto routeIs = [&](const String& key){return path.getText()==style::tr(path,key);};
    auto& langs = *dynamic_cast<ComboBox*>(find(editor,"language"));
    auto selectPage = [&](int page) { dynamic_cast<Button*>(find(editor,"tab"+String(page)))->onClick(); };
    auto waitForDisplay = [&]
    {
        for (int i=0; i<100 && fx.peaks[0].load()>0; ++i)
        {
            Thread::sleep(5);
            Timer::callPendingTimersSynchronously();
        }
        check(fx.peaks[0].load()==0,"Monitor refresh timed out");
    };
    MidiBuffer midi;
    AudioBuffer<float> audio(2,12288);
    auto play = [&](float l,float r,bool host=false)
    {
        for (int i=0; i<audio.getNumSamples(); ++i)
        {
            float x = (float)std::sin(i*MathConstants<double>::twoPi*750/48000);
            audio.setSample(0,i,x*l);
            audio.setSample(1,i,x*r);
        }
        if (host) fx.processBlockBypassed(audio,midi);
        else fx.processBlock(audio,midi);
        waitForDisplay();
    };
    check(!ref.isEnabled(),"Reference capture should wait for signal");
    struct Listener final : AudioProcessorListener
    {
        void audioProcessorParameterChanged(AudioProcessor*,int,float) override {}
        void audioProcessorChanged(AudioProcessor*,const ChangeDetails& change) override
        {
            if (change.nonParameterStateChanged) ++edits;
        }
        int edits = 0;
    } host;
    fx.addListener(&host);
    auto original = fx.readValues();
    play(0.25f,0.5f);
    const int col = roundToInt(ui::Spectrum::columnFor(750));
    check(ref.isEnabled() && !plot.hasReference(),"Reference not ready");
    ref.onClick();
    check(plot.hasReference() && ref.getToggleState(),"Capture state");
    for (int i=0; i<4; ++i) play(0.5f,0.25f);
    check(std::abs(plot.difference(0,col).value_or(0)-6.0206f)<0.02f
        && std::abs(plot.difference(1,col).value_or(0)+6.0206f)<0.02f,"Stereo dB reference");
    check(!plot.difference(0,1),"Difference against noise floor");
    plot.pin(col);
    selectPage(6);
    for (int lang : {2,3,1})
    {
        langs.setSelectedId(lang,sendNotificationSync);
        check(plot.hasReference() && ref.getTitle()==style::tr(plot,"spectrum.clear"),"Reference language");
        for (auto key : {"spectrum.capture","spectrum.clear"})
            check(GlyphArrangement::getStringWidth(style::font(13.5f,true),style::tr(plot,key))<=79,"Reference width");
        check(GlyphArrangement::getStringWidth(style::font(14.5f,true),outputCard.meter.getTitle())<=164,"Reduction width");
        for (int size : {798,1064,1596})
        {
            editor.setSize(size,size*680/1064);
            check(editor.getComponentAt(editor.getLocalPoint(&ref,ref.getLocalBounds().getCentre()))==&ref,
                  "Reference hit target");
            if (screenshots) snapshot(editor,"reference-"+String(lang)+"-"+String(size)+".png");
        }
    }
    editor.setSize(1064,680);
    check(host.edits==3,"Host notification on language change");
    auto& profile = *find(editor,"ddcOnLoad")->findParentComponentOfClass<ui::CorrectionCard>();
    TemporaryFile file(".vdc");
    check(file.getFile().replaceWithText("invalid"),"Test file");
    profile.loadFile(file.getFile());
    check(host.edits==3,"Failed import dirtied host");
    check(file.getFile().replaceWithText("SR_44100:0.5,0,0,0,0\nSR_48000:0.5,0,0,0,0"),"Test file");
    profile.loadFile(file.getFile());
    check(host.edits==4,"Missing host file notification");
    profile.remove.onClick();
    check(host.edits==5,"Missing host clear notification");
    fx.removeListener(&host);
    plot.pin(-1);
    ref.onClick();
    check(!plot.hasReference() && fx.readValues()==original && !fx.presetStatus().modified,
          "Reference changed audio or preset");
    ref.onClick();
    fx.prepareToPlay(96000,512);
    plot.update(96000);
    check(!plot.hasReference() && !ref.isEnabled(),"Old reference across rate change");
    fx.prepareToPlay(48000,512);
    play(2.0f,0.25f);
    check(outputCard.wetPath && outputCard.meter.tenths[0]==60 && outputCard.meter.tenths[1]==0,
          "Limiter must show independent channel reductions");
    if (screenshots) snapshot(editor,"limiter.png");
    play(2.0f,0.25f,true);
    check(!preview.isEnabled() && !outputCard.wetPath && outputCard.meter.tenths[0]==0,"Host bypass meter");
    check(!mono.isEnabled() && routeIs("path.host"),"Host bypass routing feedback");
    if (screenshots) snapshot(editor,"host-bypass.png");
    play(0.25f,2.0f);
    check(preview.isEnabled() && outputCard.wetPath && outputCard.meter.tenths[1]==60,"Host bypass recovery");
    preview.setHeld(true);
    play(2.0f,2.0f);
    check(!outputCard.wetPath && outputCard.meter.tenths[1]==0,"Audition meter");
    preview.setHeld(false);
    play(0.2f,-0.1f);
    check(phase.reading==-100 && mono.isEnabled(),"Negative correlation");
    if (screenshots) snapshot(editor,"anti-phase.png");
    const auto prior = fx.readValues();
    mono.mouseDown(pointerAt(mono,{21,15}));
    play(0.2f,-0.1f);
    check(fx.auditionMono.load() && routeIs("master.title") && phase.reading==100
          && audio.getSample(0,12000)==audio.getSample(1,12000),"Live mono routing");
    if (screenshots) snapshot(editor,"mono.png");
    mono.mouseUp(pointerAt(mono,{21,15},0));
    check(!fx.auditionMono.load() && mono.keyPressed(KeyPress(KeyPress::spaceKey)) && fx.auditionMono.load(),
          "Mono mouse release / Space");
    mono.focusLost(Component::focusChangedDirectly);
    check(!fx.auditionMono.load() && fx.readValues()==prior,"Focus loss or automation");
    setValue(fx.state,mix,0);
    play(2.0f,2.0f);
    check(!outputCard.wetPath && outputCard.meter.tenths[0]==0,"Dry meter");
    check(!mono.isEnabled() && routeIs("path.dry"),"Dry-only routing");
    if (screenshots) snapshot(editor,"dry-only.png");
    setValue(fx.state,mix,100);
    setValue(fx.state,triOn,1);
    setValue(fx.state,dynamicEqOn,1);
    setValue(fx.state,compLowMidOn,1);
    setValue(fx.state,dyn4Gain,4);
    browser.launch.onClick();
    check(browser.count==2 && browser.blocked==2,"Hidden bands affected status");
    auto* pending = find(editor,"triOn")->findParentComponentOfClass<ui::Switch>();
    check(pending->waiting,"No warning on inactive multiband switch");
    if (screenshots) snapshot(editor,"pending-effects.png");
    setValue(fx.state,multiBands,1);
    setValue(fx.state,dynamicBands,3);
    browser.update();
    check(browser.blocked==0,"Active bands still marked pending");
    check(!pending->waiting,"Stale card warning");
    browser.launch.onClick();
    defaults(fx.state);
    fx.reset();
    selectPage(0);
    std::cout<<"Spectrum comparison, wet reduction, bypass and pending effects passed"<<std::endl;
}
