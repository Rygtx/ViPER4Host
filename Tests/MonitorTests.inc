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

void monitorTests(Processor& fx, Component& editor, bool screenshots)
{
    auto& plot = *dynamic_cast<ui::Spectrum*>(find(editor,"outputSpectrum"));
    auto& ref = *dynamic_cast<Button*>(find(editor,"spectrumReference"));
    auto& outputCard = *dynamic_cast<ui::OutputCard*>(find(editor,"ceiling")->findParentComponentOfClass<ui::Card>());
    auto& browser = *dynamic_cast<ui::EffectBrowser*>(find(editor,"effectBrowser"));
    auto& preview = *dynamic_cast<ui::DryPreview*>(find(editor,"dryPreview"));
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
    if (screenshots) snapshot(editor,"host-bypass.png");
    play(0.25f,2.0f);
    check(preview.isEnabled() && outputCard.wetPath && outputCard.meter.tenths[1]==60,"Host bypass recovery");
    preview.setHeld(true);
    play(2.0f,2.0f);
    check(!outputCard.wetPath && outputCard.meter.tenths[1]==0,"Audition meter");
    preview.setHeld(false);
    setValue(fx.state,mix,0);
    play(2.0f,2.0f);
    check(!outputCard.wetPath && outputCard.meter.tenths[0]==0,"Dry meter");
    setValue(fx.state,mix,100);
    setValue(fx.state,triOn,1);
    setValue(fx.state,dynamicEqOn,1);
    setValue(fx.state,compLowMidOn,1);
    setValue(fx.state,dyn4Gain,4);
    browser.launch.onClick();
    check(browser.count==2 && browser.blocked==2,"Hidden bands affected status");
    if (screenshots) snapshot(editor,"pending-effects.png");
    setValue(fx.state,multiBands,1);
    setValue(fx.state,dynamicBands,3);
    browser.update();
    check(browser.blocked==0,"Active bands still marked pending");
    browser.launch.onClick();
    defaults(fx.state);
    fx.reset();
    selectPage(0);
    std::cout<<"Spectrum comparison, wet reduction, bypass and pending effects passed"<<std::endl;
}
