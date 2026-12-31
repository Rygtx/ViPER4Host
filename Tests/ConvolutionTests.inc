// Write a temporary PCM16 WAV so tests exercise the full import path.
void loadImpulse(Processor& fx, const AudioBuffer<float>& ir)
{
    TemporaryFile file(".wav");
    MemoryOutputStream data;
    const auto channels = (short)ir.getNumChannels();
    const int bytes = ir.getNumSamples()*channels*2;
    data.write("RIFF",4); data.writeInt(36+bytes); data.write("WAVEfmt ",8); data.writeInt(16);
    data.writeShort(1); data.writeShort(channels); data.writeInt(48000); data.writeInt(96000*channels);
    data.writeShort(2*channels); data.writeShort(16); data.write("data",4); data.writeInt(bytes);
    for (int i=0; i<ir.getNumSamples(); ++i)
        for (int ch=0; ch<channels; ++ch)
            data.writeShort((short)roundToInt(32768*ir.getSample(ch,i)));
    check(file.getFile().replaceWithData(data.getData(),data.getDataSize())
          && fx.correction.load(irOn,file.getFile()),"Load test impulse");
}

void convolutionTests(Processor& fx)
{
    defaults(fx.state);
    fx.prepareToPlay(48000,256);
    setValue(fx.state,irOn,1);
    MidiBuffer midi;
    float error = 0;
    for (int length : {16,127,4096,4097,6144,8209,262144})
    {
        // Sparse FIR with taps on either side of partition boundaries. Use
        // exactly representable PCM16 weights and an independent time-domain sum.
        const int frames = length*2+1537;
        AudioBuffer<float> ir(2,length), audio(2,frames), reference(2,frames);
        Random rng(length);
        ir.clear();
        reference.clear();
        for (int ch=0; ch<2; ++ch)
        {
            for (int i=0; i<frames; ++i)
                audio.setSample(ch,i,0.25f*(rng.nextFloat()-0.5f));
            for (int tap : {0,1,31,127,128,255,256,2047,2048,4095,4096,4097,6143,6144,8192,131071,length-1})
                if (tap<length)
                    ir.setSample(ch,tap,(ch ? -1.0f : 1.0f)*(tap%5+1)/64);
            for (int tap=0; tap<length; ++tap)
                if (const auto weight = ir.getSample(ch,tap); weight!=0)
                {
                    const int delay = tap+Processor::latency;
                    reference.addFrom(ch,delay,audio,ch,0,frames-delay,weight);
                }
        }
        loadImpulse(fx,ir);
        fx.reset();
        constexpr int chunks[] {1,7,64,113,257,31,512,1109};
        for (int pos=0, block=0; pos<frames; ++block)
        {
            const int n = std::min(frames-pos,chunks[block%std::size(chunks)]);
            AudioBuffer<float> view(audio.getArrayOfWritePointers(),2,pos,n);
            fx.processBlock(view,midi);
            pos += n;
        }
        for (int ch=0; ch<2; ++ch)
        {
            audio.addFrom(ch,0,reference,ch,0,frames,-1.0f);
            error = std::max(error,audio.getMagnitude(ch,0,frames));
        }
        check(error<2.0e-6f,"Convolution differs from FIR, length "+String(length)+" error "+String(error,8));
        fx.reset();
        audio.clear();
        fx.processBlock(audio,midi);
        check(audio.getMagnitude(0,frames)==0,"Convolution history survived reset");
    }
    // Change a running convolution without resetting the processor. A previous
    // kernel's delayed tap must not return when re-enabled or replaced.
    AudioBuffer<float> ir(1,8193), signal(2,9600);
    ir.clear();
    ir.setSample(0,8192,0.5f);
    loadImpulse(fx,ir);
    for (bool replace : {false,true})
    {
        signal.clear();
        signal.setSample(0,0,0.25f);
        AudioBuffer<float> first(signal.getArrayOfWritePointers(),2,0,4100);
        fx.processBlock(first,midi);
        if (replace)
        {
            ir.clear();
            ir.setSample(0,0,0.25f);
            loadImpulse(fx,ir);
        }
        else
        {
            setValue(fx.state,irOn,0);
            first.clear();
            fx.processBlock(first,midi);
            setValue(fx.state,irOn,1);
        }
        signal.clear();
        if (replace) signal.setSample(1,0,0.25f);
        fx.processBlock(signal,midi);
        check(signal.getMagnitude(0,0,signal.getNumSamples())<1.0e-6f,"Stale IR tail after switch");
        if (replace) check(std::abs(signal.getSample(1,Processor::latency)-0.0625f)<1.0e-6f,
                           "Live mono IR replacement");
    }
    fx.correction.clear(irOn);
    defaults(fx.state);
    std::cout << "Stereo FIR vs time-domain reference, max error " << error << std::endl;

    auto& model = fx.correction;
    auto v = fx.readValues();
    v[vheOn] = 1;
    for (int rate : {44100,48000})
    {
        fx.prepareToPlay(rate,256);
        const auto render = [&](int level, int block)
        {
            std::vector<float> out(2*4608);
            out[0] = out[1] = 0.125f;
            v[vheLevel] = (float)level;
            for (int i=0; i<4608; i+=block)
                model.process(out.data()+2*i,std::min(block,4608-i),v);
            return out;
        };
        for (int level=0; level<5; ++level)
        {
            const auto reference = render(level,256);
            check(std::any_of(reference.begin(),reference.end(),[](float x){ return std::abs(x)>0.001f; }),
                  "Silent VHE bank");
            // Leave a partial impulse in this bank, then toggle away and back.
            float pulse[] {1.0f,1.0f};
            model.process(pulse,1,v);
            v[vheLevel] = (float)((level+1)%5);
            model.process(pulse,1,v);
            const auto actual = render(level,37);
            for (size_t i=0; i<actual.size(); ++i)
                check(std::abs(actual[i]-reference[i])<1.0e-6f,"VHE bank retained old audio or changed with block size");
        }
    }
    std::cout << "Live IR replacement and all five VHE banks at 44.1/48 kHz passed" << std::endl;
}

// Deliberately opt-in. Time only processing, with the editor closed and all
// files already loaded. Allow the longest delay line to fill before timing.
void benchmark(Processor& fx)
{
    using Clock = std::chrono::steady_clock;
    MidiBuffer midi;
    fx.prepareToPlay(48000,256);
    const auto measure = [&](const String& name, int warmup=4096)
    {
        for (const int size : {64,256})
        {
            fx.reset();
            AudioBuffer<float> audio(2,size), input(2,size);
            Random rng(42);
            for (int ch=0; ch<2; ++ch)
                for (int i=0; i<size; ++i)
                    input.setSample(ch,i,(rng.nextFloat()-0.5f)*0.125f);
            const auto process = [&]
            {
                for (int ch=0; ch<2; ++ch) audio.copyFrom(ch,0,input,ch,0,size);
                fx.processBlock(audio,midi);
            };
            for (int i=0; i<warmup; i+=size) process();
            std::array<double,5> times;
            for (auto& time : times)
            {
                const auto start = Clock::now();
                for (int i=0; i<48000; i+=size) process();
                const auto elapsed = std::chrono::duration<double,std::milli>(Clock::now()-start);
                time = elapsed.count()*48000.0/(((48000+size-1)/size)*size);
            }
            std::sort(times.begin(),times.end());
            std::cout << name << " | " << size << " frames | " << times[2] << " ms/s" << std::endl;
        }
    };
    measure("Default");
    setValue(fx.state,eqOn,1);
    for (int bank : {0,3})
    {
        setValue(fx.state,eqBands,(float)bank);
        measure("Graphic EQ "+String(graphicBanks[bank].size));
    }
    defaults(fx.state);
    setValue(fx.state,dynamicEqOn,1);
    setValue(fx.state,dynamicBands,9);
    measure("Dynamic EQ 10 flat");
    for (int i=0; i<10; ++i)
    {
        setValue(fx.state,dynamicKey(i,filterGain),i%2 ? 4.0f : -4.0f);
        setValue(fx.state,dynamicKey(i,filterThreshold),-32);
    }
    measure("Dynamic EQ 10 active",48000);
    defaults(fx.state);
    setValue(fx.state,lufsOn,1);
    measure("LUFS",5*48000); // Fill all 40 gated windows.
    defaults(fx.state);
    setValue(fx.state,ddcOn,1);
    for (int count : {16,128})
    {
        TemporaryFile file(".vdc");
        const auto row = "1,0.125,0,-0.125,0" + String::repeatedString(",1,0.125,0,-0.125,0",count-1);
        check(file.getFile().replaceWithText("SR_44100:"+row+"\nSR_48000:"+row)
              && fx.correction.load(ddcOn,file.getFile()),"Load benchmark DDC");
        measure("DDC "+String(count));
    }
    fx.correction.clear(ddcOn);
    defaults(fx.state);
    setValue(fx.state,vheOn,1);
    measure("VHE");
    setValue(fx.state,vheOn,0);
    setValue(fx.state,irOn,1);
    for (const int length : {32,4096,262144})
    {
        AudioBuffer<float> ir(2,length);
        Random rng(1234);
        for (int ch=0; ch<2; ++ch)
            for (int i=0; i<length; ++i)
                ir.setSample(ch,i,(rng.nextFloat()-0.5f)/std::sqrt((float)length));
        loadImpulse(fx,ir);
        measure("IR "+String(length),length);
    }
    fx.releaseResources();
}
