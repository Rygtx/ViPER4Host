// Included in the test namespace after the shared helpers.
std::vector<float> probe(Processor& fx, int size=4096, int chunk=256, float testScale=1.0f)
{
    fx.reset();
    MidiBuffer midi;
    std::vector<float> result(size*2);
    AudioBuffer<float> buffer(2,chunk);
    Random noise(1729);
    for (int pos=0; pos<size; pos+=chunk)
    {
        const int n = std::min(chunk,size-pos);
        buffer.setSize(2,n,false,false,true);
        for (int i=0; i<n; ++i)
        {
            const float t = MathConstants<float>::twoPi*(pos+i)/48000;
            buffer.setSample(0,i,0.14f*std::sin(60*t)+0.08f*std::sin(1370*t)+0.2f*(noise.nextFloat()-0.5f));
            buffer.setSample(1,i,0.12f*std::sin(145*t)+0.07f*std::sin(6000*t)+0.1f*(noise.nextFloat()-0.5f));
        }
        if (testScale!=1.0f)
        {
            if (testScale>10)
                for (int i=0; i<n; ++i)
                    buffer.addSample(0,i,0.25f*std::sin(MathConstants<float>::twoPi*300*(pos+i)/48000));
            buffer.applyGain(testScale*(pos%4096<1024 ? 1.0f : 0.08f));
            if (testScale>1 && pos%4096==0)
            {
                buffer.setSample(0,0,1.6f);
                buffer.setSample(1,0,-1.4f);
            }
        }
        fx.processBlock(buffer,midi);
        for (int i=0; i<n; ++i)
            for (int ch=0; ch<2; ++ch)
            {
                auto x = buffer.getSample(ch,i);
                check(std::isfinite(x) && std::abs(x)<=1.0001f,"Non-finite or unbounded probe");
                result[2*(pos+i)+ch] = x;
            }
    }
    return result;
}

float difference(const std::vector<float>& a,const std::vector<float>& b)
{
    check(a.size()==b.size(),"Mismatched audio length");
    float peak = 0;
    for (size_t i=0; i<a.size(); ++i) peak = std::max(peak,std::abs(a[i]-b[i]));
    return peak;
}

// Measure the whole signal path, including the limiter. Allow two seconds for
// startup and compare one second of integer-period, in-phase stereo sine.
float sineResponse(Processor& fx,int rate,int hz,double peak=0.125)
{
    fx.prepareToPlay(rate,256);
    MidiBuffer midi;
    AudioBuffer<float> audio(2,256);
    double energy = 0;
    for (int pos=0; pos<3*rate; pos+=256)
    {
        const int n = std::min(256,3*rate-pos);
        audio.setSize(2,n,false,false,true);
        for (int i=0; i<n; ++i)
        {
            const float x = (float)(peak*std::sin(MathConstants<double>::twoPi*hz*(pos+i)/rate));
            audio.setSample(0,i,x);
            audio.setSample(1,i,x);
        }
        fx.processBlock(audio,midi);
        for (int i=std::max(0,2*rate-pos); i<n; ++i)
        {
            const double x = audio.getSample(0,i);
            energy += x*x;
        }
    }
    return (float)(10*std::log10(energy/(rate*peak*peak/2)));
}

void bassDefaultTests(Processor& fx)
{
    for (int rate : {44100,48000,96000,192000})
        for (Key k : {bassOn,monoOn,systemOn})
        {
            defaults(fx.state);
            setValue(fx.state,k,1);
            const float sub = sineResponse(fx,rate,25);
            const float low = sineResponse(fx,rate,40);
            const float mid = sineResponse(fx,rate,1000);
            std::cout << defs[k].id << " " << rate << " Hz, dB at 25/40/1000 Hz: "
                      << sub << " / " << low << " / " << mid << std::endl;
            check(sub>1 && sub<4 && low>1 && low<4 && std::abs(mid)<0.1f,
                  "Unexpected initial bass response " + String(defs[k].id));
        }
    defaults(fx.state);
}

void levelDefaultTests(Processor& fx)
{
    auto set = [&](Key k,float v){ setValue(fx.state,k,v); };
    auto db = [&](int hz,double peak=0.125){ return sineResponse(fx,48000,hz,peak); };
    // Each comparison starts from a newly prepared DSP, without touching saved settings.
    defaults(fx.state);
    set(fetOn,1);
    const float regular = db(1000,0.5);
    set(fetRaw,1);
    const float raw = db(1000,0.5);
    set(fetSlope,-1);
    const float limiting = db(1000,0.5);
    check(std::abs(regular+7.97f)<0.1f && std::abs(regular-raw)<0.06f
          && std::abs(limiting+11.96f)<0.1f,"FET manual ratio conversion");
    std::cout << "FET at 1 kHz (3:1 / -0.67 / -1), dB: " << regular << " / " << raw
              << " / " << limiting << std::endl;

    defaults(fx.state);
    set(triOn,1);
    const float three = db(5000);
    set(multiBands,1);
    const float five = db(5000);
    check(std::abs(three)<0.0001f && std::abs(five)<0.0001f,"Idle multiband coloured 5 kHz");
    std::cout << "All bands off at 5 kHz (3 / 5 bands), dB: " << three << " / " << five << std::endl;

    defaults(fx.state);
    set(reverbOn,1);
    set(wet,0);
    const float unity = db(1000);
    set(reverbDry,100);
    const float doubled = db(1000);
    check(std::abs(unity)<0.01f && std::abs(doubled-6.02f)<0.01f,"Reverb dry mapping");

    defaults(fx.state);
    set(playOn,1);
    const float quiet = db(2200,0.01);
    const float loud = db(2200,0.5);
    set(playMax,1);
    check(std::abs(quiet-6.02f)<0.05f && loud<0 && std::abs(db(2200,0.01))<0.01f,
          "Playback gain limit");
    std::cout << "Reverb dry 50/100%, playback quiet/loud, dB: " << unity << " / " << doubled
              << " / " << quiet << " / " << loud << std::endl;

    defaults(fx.state);
    set(systemOn,1);
    const float low = db(40), upper = db(100);
    set(xLow,100);
    set(sideLow,50);
    set(sideHigh,50);
    set(strength,50);
    const float appLow = db(40), appUpper = db(100);
    check(low>2 && low<3 && std::abs(upper)<1,"Initial dynamic bass balance");
    std::cout << "Dynamic system 40/100 Hz, host vs app, dB: " << low << " / " << upper
              << " vs " << appLow << " / " << appUpper << std::endl;
    defaults(fx.state);
}

void transparentEffectTests(Processor& fx)
{
    const auto set = [&](Key k,float value){ setValue(fx.state,k,value); };
    float worst = 0;
    for (int rate : {44100,48000,96000,192000})
    {
        defaults(fx.state);
        fx.prepareToPlay(rate,256);
        const auto dry = probe(fx);
        set(imageOn,1);
        check(probe(fx,4096,37)==dry,"Neutral width changed samples");
        set(lowWidth,0);
        set(highWidth,200);
        const auto wide = probe(fx);
        check(difference(dry,wide)>0.01f && difference(wide,probe(fx,4096,17))<1e-6f,"Width split or reset");
        for (size_t i=0; i<wide.size(); i+=2)
            check(std::abs((wide[i]+wide[i+1])-(dry[i]+dry[i+1]))<1e-6f,"Width changed the mono mix");
        set(midWidth,0);
        set(highWidth,0);
        const auto mono = probe(fx);
        for (size_t i=0; i<mono.size(); i+=2)
            check(std::abs(mono[i]-mono[i+1])<1e-6f,"Zero width leaked side signal");

        defaults(fx.state);
        set(triOn,1);
        for (int n : {3,5})
        {
            set(multiBands,n==5);
            check(probe(fx)==dry,"Inactive bands changed audio");
            set(compMidOn,1);
            set(triRatio,1);
            const auto active = probe(fx);
            check(difference(active,probe(fx,4096,13))<1e-6f,"Multiband block size dependence");
            for (int hz : {40,120,500,1000,4000,5000,8000,16000})
                worst = std::max(worst,std::abs(sineResponse(fx,rate,hz)));
            set(compMidOn,0);
        }

        defaults(fx.state);
        set(analogOn,1);
        MidiBuffer midi;
        AudioBuffer<float> continuous(2,64);
        for (int mode : {0,1,2})
        {
            set(analogMode,mode);
            // Change model on a running stream, without a transport reset.
            for (int block=0; block<12; ++block)
            {
                for (int ch=0; ch<2; ++ch) std::fill_n(continuous.getWritePointer(ch),64,0.125f);
                fx.processBlock(continuous,midi);
                if (block>=4)
                    for (int ch=0; ch<2; ++ch)
                        check(continuous.getMagnitude(ch,0,64)>0.05f,"Muted live analog model switch");
            }
            const auto result = probe(fx);
            check(difference(result,probe(fx,4096,17))<1e-6f,"Analog model reset or block size dependence");
            check(difference(result,dry)>0.001f,"Analog coloration missing");
            for (int start=Processor::latency; start+64<=4096; start+=64)
            {
                float peak = 0;
                for (int j=0; j<128; ++j) peak = std::max(peak,std::abs(result[2*start+j]));
                check(peak>0.005f,"Muted audio during Analog X startup");
            }
        }
    }
    std::cout << "3/5 bands at 1:1, worst absolute dB error: " << worst << std::endl;
    check(worst<0.001f,"Multiband recombination changed the frequency response");
    defaults(fx.state);
}

void bankAudioTests(Processor& fx)
{
    auto set = [&](Key k,float v){ setValue(fx.state,k,v); };
    defaults(fx.state);
    fx.prepareToPlay(48000,512);
    const auto dry = probe(fx);
    set(eqOn,1);
    for (int index=0; index<4; ++index)
    {
        set(eqBands,(float)index);
        const auto grid = graphicBanks[index];
        MinPhaseIIRCoeffs source;
        source.UpdateCoeffs(grid.size,48000);
        const auto neutral = probe(fx);
        for (int i=0; i<grid.size; ++i)
        {
            const auto key = offsetKey(grid.start,i);
            const auto name = String(defs[key].label);
            check(std::abs(name.getFloatValue()*(name.endsWithChar('k') ? 1000 : 1)-source.GetIndexFrequency(i))<0.01,
                  "Frequency grid mismatch "+name);
            set(key,8);
            check(difference(probe(fx),neutral)>1.0e-5f,"Graphic band inactive "+String(defs[key].id));
            set(key,0);
        }
        set(index==0 ? eq31_31 : eq31,9);
        check(difference(probe(fx),neutral)<1.0e-6f,"Inactive EQ bank changed output");
        set(index==0 ? eq31_31 : eq31,0);
    }
    defaults(fx.state);
    set(dynamicEqOn,1);
    set(filterGain,0);
    for (int i=0; i<10; ++i)
    {
        set(dynamicBands,(float)i);
        const auto key = [&](Key k){ return dynamicKey(i,k); };
        set(key(filterThreshold),-65);
        set(key(filterAttack),1);
        set(key(filterGain),-6);
        auto active = probe(fx);
        check(difference(dry,active)>1.0e-4f,"Inactive dynamic band "+String(i+1));
        set(key(filterFreq),1100);
        check(difference(active,probe(fx))>1.0e-4f,"Dynamic frequency "+String(i+1));
        set(key(filterType),1);
        set(key(filterGain),12);
        set(key(filterQ),8);
        check(difference(dry,probe(fx))>1.0e-4f,"Silent dynamic shelf "+String(i+1));
        if (i>0)
        {
            set(dynamicBands,(float)(i-1));
            check(difference(dry,probe(fx))<1.0e-6f,"Inactive dynamic band still processed");
        }
        set(key(filterGain),0);
    }
    defaults(fx.state);
    set(triOn,1);
    set(independentRatios,1);
    for (int n : {3,5})
    {
        set(multiBands,n==3 ? 0 : 1);
        for (int i=0; i<n; ++i)
        {
            const auto keys = multiKeys[bandIndex(n,i)];
            set(keys.enabled(),1);
            set(keys.field(fetGain),8);
            fx.reset();
            const auto boosted = probe(fx);
            set(keys.enabled(),0);
            check(difference(boosted,probe(fx))>1.0e-4f,"Band bypass failed "+String(i+1));
            set(keys.enabled(),1);
            set(keys.field(fetGain),0);
        }
        for (int i=0; i<n-1; ++i)
        {
            const Key k = crossoverKey(n,i);
            fx.reset();
            const auto before = probe(fx);
            set(k,defs[k].initial*1.4f);
            check(difference(before,probe(fx))>1.0e-4f,"Crossover inactive "+String(defs[k].id));
            set(k,defs[k].initial);
        }
    }
    for (auto k : {bassOn,monoOn})
    {
        defaults(fx.state);
        set(k,1);
        set(k==bassOn ? bassMode : monoMode,1);
        fx.reset();
        const auto pure = probe(fx,4096,256);
        check(difference(pure,dry)>0.01f,"Pure Bass+ missing");
        check(difference(pure,probe(fx,4096,17))<1.0e-5f,"Pure Bass+ depends on block size");
        set(k==bassOn ? bassAntiPop : monoAntiPop,1);
        check(difference(pure,probe(fx))>0.001f,"Anti-pop inactive");
    }
    defaults(fx.state);
    set(systemOn,1);
    fx.reset();
    const auto system = probe(fx);
    for (auto k : {xLow,yLow,yHigh,sideLow,sideHigh,strength})
    {
        set(k,defs[k].max);
        const float delta = difference(system,probe(fx));
        check(delta>0.00001f,"Dynamic System control inactive "+String(defs[k].id));
        set(k,defs[k].initial);
    }
    defaults(fx.state);
    set(imageOn,1);
    set(lowWidth,70);
    set(highWidth,130);
    const auto image = probe(fx);
    for (auto k : {imageLow,imageHigh})
    {
        set(k,defs[k].max);
        check(difference(image,probe(fx))>1.0e-4f,"Imager crossover ineffective");
        set(k,defs[k].initial);
    }
    defaults(fx.state);
    set(reverbOn,1);
    const auto space = probe(fx);
    check(std::equal(space.begin(),space.begin()+2048,dry.begin(),
                     [](float a,float b){return std::abs(a-b)<1.0e-6f;})
          && difference(space,dry)>0.001f,"Reverb must preserve the direct signal and add reflections");
    set(wet,0);
    set(reverbDry,25);
    auto half = probe(fx);
    check(std::abs(half[1200]-dry[1200]*0.5f)<1.0e-5f,"Reverb dry level");
    defaults(fx.state);
    set(fetOn,1);
    set(fetThreshold,-30);
    fx.reset();
    auto fet = probe(fx);
    set(fetRaw,1);
    set(fetSlope,-1.5f);
    check(difference(fet,probe(fx))>0.001f,"Raw compressor slope ineffective");
    set(fetKneeAuto,1);
    set(fetGainAuto,1);
    set(fetAttackAuto,1);
    set(fetReleaseAuto,1);
    const auto automatic = probe(fx);
    check(difference(fet,automatic)>0.001f,"Compressor automatic modes ineffective");
    defaults(fx.state);
    set(lufsOn,1);
    set(target,-8);
    set(lufsSpeed,0);
    const auto slow = probe(fx,48000);
    set(lufsSpeed,1);
    const auto medium = probe(fx,48000);
    set(lufsSpeed,2);
    check(difference(slow,medium)>0.0001f && difference(medium,probe(fx,48000))>0.0001f,"LUFS speed ineffective");
    defaults(fx.state);
    set(vheOn,1);
    auto last = dry;
    for (int i=0; i<5; ++i)
    {
        set(vheLevel,(float)i);
        auto level = probe(fx);
        check(difference(last,level)>0.0001f && difference(dry,level)>0.0001f,"VHE level "+String(i));
        last = level;
    }
    defaults(fx.state);
    std::cout << "81 graphic gains, 10 dynamic bands, 3/5 compressors, Pure Bass+, LUFS and VHE audio passed" << std::endl;
}

// Exercise each host control independently, with the required algorithm,
// input level and side-chain mode. Recreate the DSP for both sides of each
// comparison so a filter tail from the previous run cannot make a test pass.
void parameterAudioAudit(Processor& fx)
{
    int tested = 0;
    StringArray missed;
    const auto set = [&](Key key,float v){ setValue(fx.state,key,v); };
    for (int index=0; index<numKeys; ++index)
    {
        const auto k = (Key)index;
        defaults(fx.state);
        const auto& d = defs[k];
        float a = d.min, b = d.kind==Definition::choice ? 1.0f : d.max;
        int samples = 8192;
        float scale = 1;
        if (k<=output) set(output,-9);
        if (k>=bassOn && k<=bassGain || k==bassAntiPop) set(bassOn,1);
        if (k>=clarityOn && k<=clarityGain) set(clarityOn,1);
        if (k>=tubeOn && k<=tubeMix) set(tubeOn,1);
        if (k>=reverbOn && k<=wet || k==reverbDry) { set(reverbOn,1); samples=16384; }
        if (k>=monoOn && k<=monoGain || k==monoMode || k==monoAntiPop) set(monoOn,1);
        if (k>=psyOn && k<=psyOriginal) set(psyOn,1);
        if (k>=spectrumOn && k<=exciter) set(spectrumOn,1);
        if (k==analogOn || k==analogMode) { set(analogOn,1); samples=24000; }
        if (k>=fieldOn && k<=depth) set(fieldOn,1);
        if (k>=diffOn && k<=diffLP) set(diffOn,1);
        if (k>=imageOn && k<=highWidth || k==imageLow || k==imageHigh)
        {
            set(imageOn,1);
            set(lowWidth,70);
            set(highWidth,130);
        }
        if (k==cureOn || k==curePreset) set(cureOn,1);
        if (k==eqOn || graphicGain(k) || k==eqBands)
        {
            set(eqOn,1);
            for (int j=0; j<4; ++j)
                if (k>=graphicBanks[j].start && k<graphicBanks[j].start+graphicBanks[j].size) set(eqBands,(float)j);
        }
        if (k>=dynamicEqOn && k<=filterRelease || k>=dynamicBands && k<=dyn10Release)
        {
            set(dynamicEqOn,1);
            set(dynamicBands,9);
            const int i = k<dyn2Type ? 0 : (k-dyn2Type)/7+1;
            set(dynamicKey(i,filterGain),-8);
            set(dynamicKey(i,filterThreshold),-32);
            if (k==dynamicBands) set(dyn2Gain,7);
            scale=0.9f;
        }
        if (k>=playOn && k<=playLevel) { set(playOn,1); samples=36000; scale=0.08f; }
        if (k==lufsSpeed || k>=lufsOn && k<=maxGain) { set(lufsOn,1); samples=36000; }
        if (k>=systemOn && k<=sideHigh || k>=xLow && k<=yHigh) set(systemOn,1);
        if (k>=channelOn && k<=rightGain) { set(channelOn,1); set(leftGain,-8); }
        if (k==ceiling) scale=2;
        if (k==irOn || k==irCross) set(irOn,1);
        if (k==vheOn || k==vheLevel) set(vheOn,1);
        if (k>=triOn && k<=triRatio || k>=multiBands && k<fetKnee || k>=compLowOn)
        {
            set(triOn,1);
            for (auto band : multiKeys) set(band.enabled(),1);
            set(multiBands,k==split3a || k==split3b ? 0 : 1);
            set(independentRatios,k==triRatio ? 0 : 1);
            set(triRatio,8);
            set(lowThreshold,-35);
            if (k==split3b || k==split5b || k==split5c || k==split5d) a=defs[k].initial*0.75f;
            if (k==split3a || k==split5a || k==split5b || k==split5c) b=defs[k].initial*1.3f;
        }
        for (int j=-1; j<5; ++j)
        {
            const auto keys = j<0 ? fetKeys : multiKeys[j];
            if (k!=keys.threshold && k!=keys.ratio && k!=keys.attack && k!=keys.release
                && !(k>=keys.options && k<=keys.field(fetSlope)) && k!=keys.enabled()) continue;
            if (j<0) set(fetOn,1);
            set(keys.threshold,-36);
            set(keys.ratio,5);
            set(keys.attack,3);
            set(keys.release,60);
            set(keys.field(fetGain),3);
            if (k==keys.field(fetKneeMulti)) set(keys.field(fetKneeAuto),1);
            if (k==keys.field(fetMaxAttack) || k==keys.field(fetCrest)) set(keys.field(fetAttackAuto),1);
            if (k==keys.field(fetMaxRelease)) set(keys.field(fetReleaseAuto),1);
            if (k==keys.field(fetAdapt) || k==keys.field(fetNoClip)) set(keys.field(fetGainAuto),1);
            if (k==keys.field(fetSlope)) set(keys.field(fetRaw),1);
            scale = 2.5f;
            if (k==keys.field(fetNoClip))
            {
                // A full-scale short pulse alone is attenuated by the two low
                // crossover filters. Drive them above 0 dB, trim before the limiter.
                set(output,-30);
                set(keys.attack,100);
                set(keys.threshold,-12);
                set(keys.ratio,2);
                scale = 24;
            }
            samples = 12288;
        }
        const auto render = [&](float value)
        {
            set(k,value);
            fx.prepareToPlay(48000,256);
            return probe(fx,samples,256,scale);
        };
        const auto one = render(a);
        const auto delta = difference(one,render(b));
        if (delta<=1.0e-6f) missed.add(d.id);
        else ++tested;
    }
    defaults(fx.state);
    std::cout << "Independent audio A/B: " << tested << " changed, "
              << missed.size() << " unexplained" << std::endl;
    check(missed.isEmpty(),"No proven audio change: "+missed.joinIntoString(", "));
    set(dynamicEqOn,1);
    set(filterThreshold,-80);
    set(filterAttack,1);
    set(filterGain,0);
    fx.prepareToPlay(48000,256);
    const auto flat = probe(fx);
    set(filterGain,0.1f);
    check(difference(flat,probe(fx))>1.0e-5f,"Dynamic EQ ignores first 0.1 dB step");
    // Above threshold but below full engagement, a 0.1 dB target still
    // requires a fractional response in both directions.
    set(filterThreshold,-17);
    for (float step : {-0.1f,0.1f})
    {
        set(filterGain,step);
        check(difference(flat,probe(fx))>1.0e-5f,"Dynamic EQ ignored partial 0.1 dB step");
    }
    defaults(fx.state);
}

void fileTests(Processor& fx)
{
    defaults(fx.state);
    fx.prepareToPlay(48000,512);
    auto& model = fx.correction;
    TemporaryFile vdc(".vdc");
    AudioBuffer<float> ir(1,32);
    ir.clear();
    ir.setSample(0,0,0.5f);
    loadImpulse(fx,ir);
    check(vdc.getFile().replaceWithText("SR_44100:0.25,0,0,0,0\nSR_48000:0.5,0,0,0,0"),"Write test VDC");
    check(model.load(ddcOn,vdc.getFile()),"File import");
    check(vdc.getFile().replaceWithText("SR_44100:1,0,0,2,0\nSR_48000:1,0,0,0,0"),"Write invalid profile");
    check(!model.load(ddcOn,vdc.getFile()) && !model.load(irOn,vdc.getFile()),"Bad file accepted");
    parameterAudioAudit(fx);
    auto dry = probe(fx,1024);
    setValue(fx.state,irOn,1);
    check(std::abs(probe(fx,1024)[800]-0.5f*dry[800])<1.0e-5f,"WAV impulse gain");
    setValue(fx.state,irCross,100);
    setValue(fx.state,ddcOn,1);
    auto both = probe(fx,1024);
    check(std::abs(both[800]-0.25f*dry[801])<1.0e-5f,"DDC gain and IR channel swap");
    MemoryBlock saved;
    fx.getStateInformation(saved);
    model.clear(irOn); model.clear(ddcOn);
    check(difference(dry,probe(fx,1024))<1.0e-6f,"File clear");
    fx.setStateInformation(saved.getData(),(int)saved.getSize());
    check(difference(both,probe(fx,1024))<1.0e-6f,"Embedded correction data restore");
    const auto revision = model.revision.load();
    const auto original = fx.readValues();
    auto corrupt = AudioProcessor::getXmlFromBinary(saved.getData(),(int)saved.getSize());
    corrupt->setAttribute("editorLanguage",2);
    corrupt->getChildByAttribute("id","irCross")->setAttribute("value",0);
    corrupt->removeAttribute("irOnData");
    corrupt->removeAttribute("irOnFile");
    for (auto payload : {"invalid!", "QUJD", ""})
    {
        corrupt->setAttribute("ddcOnData",payload);
        MemoryBlock broken;
        AudioProcessor::copyXmlToBinary(*corrupt,broken);
        fx.setStateInformation(broken.getData(),(int)broken.getSize());
        check(model.revision.load()==revision && fx.readValues()==original && fx.language.load()==0
              && difference(both,probe(fx,1024))<1e-6f,"Corrupt DDC partially restored a project");
    }
    fx.prepareToPlay(44100,256);
    check(std::abs(probe(fx,1024)[800]-0.25f*dry[800])<1.0e-5f,"44.1 kHz DDC and IR mismatch");
    fx.prepareToPlay(96000,256);
    setValue(fx.state,vheOn,1);
    check(difference(dry,probe(fx,1024))<1.0e-6f,"Mismatched correction rate did not bypass");
    model.clear(irOn); model.clear(ddcOn);
    defaults(fx.state);
    std::cout << "WAV/VDC import, reject, recall, channel cross-mix and rate checks passed" << std::endl;
}

struct EditorView
{
    int page;
    const char* subTab;
    const char* suffix;
    std::vector<Key> effects;
};

const EditorView editorViews[] {
    {0,"","",              {clarityOn,spectrumOn,tubeOn,analogOn}},
    {1,"","",              {bassOn,monoOn,psyOn,systemOn}},
    {2,"","",              {eqOn,dynamicEqOn}},
    {3,"spaceField","",    {fieldOn,diffOn,imageOn,reverbOn}},
    {3,"spaceHeadphones","-headphones",{vheOn,cureOn}},
    {4,"compressionFet","",{fetOn}},
    {4,"compressionBands","-bands",{triOn}},
    {5,"","",              {irOn,ddcOn,speakerOn}},
    {6,"","",              {playOn,lufsOn,channelOn,ceiling}}
};

void selectView(Processor& fx,Component& panel,const EditorView& view)
{
    const auto before = fx.readValues();
    const auto select = [&](const String& id)
    {
        auto* button = dynamic_cast<Button*>(find(panel,id));
        check(button && button->onClick && button->isVisible() && button->isEnabled(),"Missing tab "+id);
        check(panel.getComponentAt(button->getBounds().getCentre())==button,"Obscured tab "+id);
        button->onClick();
        check(button->getToggleState(),"Inactive tab "+id);
        return button;
    };
    const auto id = "tab"+String(view.page);
    select(id);
    if (*view.subTab)
    {
        auto* section = select(view.subTab);
        select("tab0");
        check(!section->isVisible(),"Subtab leaked onto tone page");
        select(id);
        check(section->isVisible() && section->getToggleState(),"Forgot subtab "+String(view.subTab));
    }
    check(fx.readValues()==before,"Navigation changed parameters on "+id);
    std::vector<Key> visible;
    int tabs = 0, sections = 0;
    for (auto* child : panel.getChildren())
    {
        if (!child->isVisible()) continue;
        if (auto* card = dynamic_cast<ui::Card*>(child))
        {
            visible.push_back(card->key);
            check(panel.getLocalBounds().contains(card->getBounds()),"Card outside panel "+ui::titleOf(card->key));
            for (auto* other : panel.getChildren())
                check(child==other || !other->isVisible() || !child->getBounds().intersects(other->getBounds()),
                      "Overlapping card "+ui::titleOf(card->key));
        }
        if (auto* tab = dynamic_cast<ui::Action*>(child); tab && tab->row)
        {
            const bool top = tab->getComponentID().startsWith("tab");
            if (top) ++tabs; else ++sections;
            check(tab->getToggleState()==(tab->getComponentID()==(top ? id : String(view.subTab))),"Tab state "+id);
        }
    }
    check(tabs==7 && sections==(*view.subTab ? 2 : 0),"Wrong tab count "+id);
    check(visible==view.effects,"Wrong effects on "+id+" "+view.subTab);
}

void reachabilityTests(Processor& fx,Component& editor,bool screenshots)
{
    const auto click = [&](String id)
    {
        auto* button = dynamic_cast<Button*>(find(editor,id));
        check(button && button->onClick && button->isVisible(),"Unreachable "+id);
        button->onClick();
    };
    auto& panel = *find(editor,"tab0")->getParentComponent();
    auto& languages = *dynamic_cast<ComboBox*>(find(editor,"language"));
    auto set = [&](Key k,float value){ setValue(fx.state,k,value); };
    for (int lang : {1,2,3})
    {
        defaults(fx.state);
        languages.setSelectedId(lang,sendNotificationSync);
        std::array<bool,numKeys> reached {};
        std::array<Component*,numKeys> widgets {};
        for (int i=0; i<numKeys; ++i)
            widgets[i] = find(panel,graphicGain((Key)i) ? "graphicPlot" :
                                    String(defs[i].id)+(defs[i].kind==Definition::choice ? "0" : ""));
        const auto visit = [&]
        {
            layoutTests(panel);
            for (int i=0; i<numKeys; ++i)
            {
                auto* w = widgets[i];
                check(w!=nullptr,"No widget "+String(defs[i].id));
                if (!w->isEnabled()) continue;
                auto* ancestor = w;
                while (ancestor!=&panel && ancestor->isVisible()) ancestor=ancestor->getParentComponent();
                if (ancestor!=&panel) continue;
                auto centre = panel.getLocalPoint(w,w->getLocalBounds().getCentre());
                if (graphicGain((Key)i))
                {
                    auto* graph = dynamic_cast<ui::GraphicPlot*>(w);
                    check(graph!=nullptr,"Missing EQ plot");
                    const int n = i-graph->grid.start;
                    if (n<0 || n>=graph->grid.size) continue;
                    const auto p = graph->point(n).roundToInt();
                    check(graph->nearest((float)p.x)==n && graph->getLocalBounds().contains(p),"Unreachable node "+String(i));
                    centre = panel.getLocalPoint(w,p);
                }
                auto* hit = panel.getComponentAt(centre);
                check(hit==w || w->isParentOf(hit),"Obscured control "+String(defs[i].id));
                reached[i]=true;
            }
        };
        for (const auto& view : editorViews)
        {
            selectView(fx,panel,view);
            visit();
            if (view.page==2)
            {
                for (int j=0; j<4; ++j)
                {
                    click("eqBands"+String(j));
                    visit();
                    const auto grid = graphicBanks[j];
                    for (int b=0; b<grid.size; ++b)
                    {
                        auto key = offsetKey(grid.start,b);
                        check(reached[key],"Missing graphic band "+String(defs[key].id));
                        set(key,4*std::sin(0.55f*b)+1.5f*std::cos(1.2f*b));
                    }
                }
                click("dynamicBands9");
                for (int b=0; b<10; ++b)
                {
                    click("editDynamic"+String(b+1));
                    visit();
                    auto* plot = dynamic_cast<ui::FilterPlot*>(find(panel,"filterPlot"));
                    check(plot && plot->isVisible() && plot->selected==b && plot->visibleBands==10,"Missing plot "+String(b+1));
                    set(dynamicKey(b,filterGain),b%2 ? 4 : -5);
                    set(dynamicKey(b,filterQ),8);
                    set(dynamicKey(b,filterType),b%3);
                    auto* q = dynamic_cast<Slider*>(widgets[dynamicKey(b,filterQ)]);
                    check(q->getValue()==(b%3 ? 5 : 8),"Wrong per-band Q");
                    if (b==9)
                    {
                        plot->mouseDown(pointerAt(*plot,plot->position(0)));
                        plot->mouseUp(pointerAt(*plot,plot->position(0)));
                        check(plot->selected==0 && find(panel,"filterGain")->isVisible(),"Plot did not switch band");
                        check(fx.readValues()[dynamicKey(b,filterGain)]==4,"Selecting a handle changed gain");
                    }
                }
                set(filterQ,1.5f);
                set(eqOn,1);
                set(dynamicEqOn,1);
                if (screenshots)
                {
                    if (lang==1) snapshot(editor,"all-bands.png");
                    auto* zoom = dynamic_cast<Button*>(find(panel,"zoomGraphic"));
                    zoom->setToggleState(true,sendNotificationSync);
                    snapshot(editor,"lang"+String(lang)+"-zoom-graphic.png");
                    zoom->setToggleState(false,sendNotificationSync);
                    zoom = dynamic_cast<Button*>(find(panel,"zoomDynamic"));
                    zoom->setToggleState(true,sendNotificationSync);
                    snapshot(editor,"lang"+String(lang)+"-zoom-dynamic.png");
                    zoom->setToggleState(false,sendNotificationSync);
                    editor.setSize(798,510);
                    snapshot(editor,"lang"+String(lang)+"-small-all-bands.png");
                    editor.setSize(1064,680);
                }
                click("editDynamic10");
                click("dynamicBands0");
                check(find(panel,"filterGain")->getParentComponent()->isVisible()
                      && !find(panel,"dyn10Gain")->getParentComponent()->isVisible(),"Out-of-range band selection");
                click("dynamicBands9");
                click("editDynamic10");
                check(fx.readValues()[dyn10Gain]==4,"Hidden frequency lost its value");
            }
            if (view.effects.front()==fetOn) { set(fetOn,1); set(fetRaw,1); visit(); }
            if (view.effects.front()==triOn)
            {
                for (int n : {3,5})
                {
                    click(n==3 ? "multiBands0" : "multiBands1");
                    set(independentRatios,1);
                    for (int j=0; j<n; ++j)
                    {
                        click("editCompressor"+String(j+1));
                        const auto& keys = multiKeys[bandIndex(n,j)];
                        visit();
                        set(keys.field(fetRaw),1);
                        visit();
                        set(keys.field(fetRaw),0);
                    }
                }
                set(triOn,1);
                set(compLowOn,1);
                set(compHighOn,1);
                set(compHighAttackAuto,1);
                set(compHighGainAuto,1);
                if (screenshots)
                {
                    if (lang==1) snapshot(editor,"five-bands.png");
                    editor.setSize(798,510);
                    snapshot(editor,"lang"+String(lang)+"-small-five-bands.png");
                    editor.setSize(1064,680);
                }
                set(split5a,1800);
                check(dynamic_cast<Label*>(find(panel,"split5bValue"))->getText()=="1801 Hz","Crossed split frequencies "+dynamic_cast<Label*>(find(panel,"split5bValue"))->getText());
            }
        }
        check(fx.readValues()[fetOn]==1 && fx.readValues()[triOn]==1,"Compressors did not remain independent");
        for (int i=0; i<numKeys; ++i) check(reached[i],"Never visible "+String(defs[i].id));
    }
    defaults(fx.state);
    languages.setSelectedId(1,sendNotificationSync);
    click("tab0");
    std::cout << "All parameters visible and hit-tested across three languages and all band modes" << std::endl;
}
