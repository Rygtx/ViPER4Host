// ID, host name, translation key or frequency, then range / choices and default (in display units).
// See Defaults.md for the app values, DSP conversions and audition tests.
SWITCH(bypass, "Bypass", "master.bypass")
KNOB(mix, "Mix", "param.dryWet", 0, 100, 1, 100, "%")
KNOB(output, "Output", "param.outputGain", -36, 6, 0.1f, 0, " dB")

SWITCH(bassOn, "ViPER Bass", "effect.bassOn")
CHOICE(bassMode, "Bass Mode", "param.mode", "Natural|Pure Bass+|Subwoofer", 0)
KNOB(bassFreq, "Bass Frequency", "param.frequency", 15, 150, 1, 60, " Hz")
KNOB(bassGain, "Bass Amount", "param.amount", 0.5f, 10, 0.1f, 0.5f, "x")
SWITCH(clarityOn, "ViPER Clarity", "effect.clarityOn")
CHOICE(clarityMode, "Clarity Mode", "param.mode", "Natural|Ozone|XHiFi", 0)
KNOB(clarityGain, "Clarity Amount", "effect.clarityOn", 0, 4.5f, 0.05f, 0.5f, "x")
SWITCH(tubeOn, "Tube Simulator", "effect.tubeOn")
CHOICE(tubeType, "Tube Model", "param.tubeType", "12AX7|12AU7|6N1P", 0)
KNOB(tubeDrive, "Tube Drive", "param.drive", 0, 100, 1, 50, "%")
KNOB(tubeMix, "Tube Mix", "param.mix", 0, 100, 1, 30, "%")
SWITCH(reverbOn, "Reverb", "effect.reverbOn")
// CRevModel's active settings (0.167 wet, rounded to 1% steps) with the
// Reverberation wrapper's unity dry path. The wrapper starts with no wet signal.
KNOB(room, "Reverb Room Size", "param.room", 0, 100, 1, 50, "%")
KNOB(damp, "Reverb Damping", "param.damping", 0, 100, 1, 50, "%")
KNOB(width, "Reverb Width", "param.width", 0, 100, 1, 100, "%")
KNOB(wet, "Reverb Wet", "param.wet", 0, 100, 1, 17, "%")

SWITCH(monoOn, "Mono Bass", "effect.monoOn")
KNOB(monoFreq, "Mono Bass Frequency", "param.frequency", 15, 150, 1, 60, " Hz")
KNOB(monoGain, "Mono Bass Gain", "param.amount", 0.5f, 10, 0.1f, 0.5f, "x")
SWITCH(psyOn, "Psychoacoustic Bass", "effect.psyOn")
KNOB(psyCut, "Harmonic Cutoff", "param.cutoff", 60, 150, 1, 80, " Hz")
KNOB(psyIntensity, "Harmonic Intensity", "param.amount", 0, 100, 1, 50, "%")
KNOB(psyOrder, "Harmonic Order", "param.order", 2, 5, 1, 3, "")
KNOB(psyOriginal, "Original Bass", "param.original", 0, 100, 1, 100, "%")
SWITCH(spectrumOn, "Spectrum Extension", "effect.spectrumOn")
KNOB(spectrumFreq, "Spectrum Reference", "param.reference", 2200, 8200, 10, 7600, " Hz")
KNOB(exciter, "Harmonic Exciter", "param.exciter", 0, 6, 0.1f, 1, "x")
SWITCH(analogOn, "Analog X", "effect.analogOn")
CHOICE(analogMode, "Analog Model", "param.model", "Light|Classic|Deep", 0)

SWITCH(fieldOn, "Field Surround", "effect.fieldOn")
KNOB(widen, "Field Widening", "param.widening", 0, 8, 0.1f, 0, "x")
KNOB(centre, "Field Centre", "param.centre", 1, 2, 0.01f, 1, "x")
KNOB(depth, "Field Depth", "param.depth", 200, 950, 10, 200, "")
SWITCH(diffOn, "Differential Surround", "effect.diffOn")
CHOICE(diffSide, "Delayed Channel", "param.delayedChannel", "Right|Left", 0)
KNOB(delayMs, "Differential Delay", "param.delay", 1, 20, 0.1f, 5, " ms")
KNOB(diffWet, "Differential Wet", "param.mix", 0, 100, 1, 100, "%")
KNOB(diffLP, "Differential Lowpass", "param.lowPass", 0, 20000, 100, 0, " Hz")
SWITCH(imageOn, "Stereo Imager", "effect.imageOn")
KNOB(lowWidth, "Low Width", "band.low", 0, 200, 1, 100, "%")
KNOB(midWidth, "Mid Width", "band.mid", 0, 200, 1, 100, "%")
KNOB(highWidth, "High Width", "band.high", 0, 200, 1, 100, "%")
SWITCH(cureOn, "Cure Crossfeed", "effect.cureOn")
CHOICE(curePreset, "Cure Crossfeed Mode", "param.crossfeedMode", "650 / 95|700 / 60|700 / 45", 0)

SWITCH(eqOn, "Graphic EQ", "effect.eqOn")
KNOB(eq31, "EQ 31 Hz", "31", -12, 12, 0.1f, 0, " dB")
KNOB(eq62, "EQ 62 Hz", "62", -12, 12, 0.1f, 0, " dB")
KNOB(eq125, "EQ 125 Hz", "125", -12, 12, 0.1f, 0, " dB")
KNOB(eq250, "EQ 250 Hz", "250", -12, 12, 0.1f, 0, " dB")
KNOB(eq500, "EQ 500 Hz", "500", -12, 12, 0.1f, 0, " dB")
KNOB(eq1k, "EQ 1 kHz", "1k", -12, 12, 0.1f, 0, " dB")
KNOB(eq2k, "EQ 2 kHz", "2k", -12, 12, 0.1f, 0, " dB")
KNOB(eq4k, "EQ 4 kHz", "4k", -12, 12, 0.1f, 0, " dB")
KNOB(eq8k, "EQ 8 kHz", "8k", -12, 12, 0.1f, 0, " dB")
KNOB(eq16k, "EQ 16 kHz", "16k", -12, 12, 0.1f, 0, " dB")
SWITCH(dynamicEqOn, "Dynamic EQ", "effect.dynamicEqOn")
// Both apps start at 60/150/400 Hz, then double the previous frequency.
// Leave room for a tenth handle instead of landing on 20 kHz twice.
#define DYNAMIC_BAND(id, name, hz, q) \
    CHOICE(id##Type, name " Shape", "param.type", "Peak|Low shelf|High shelf", 0) \
    KNOB(id##Freq, name " Frequency", "param.frequency", 20, 20000, 1, hz, " Hz") \
    KNOB(id##Q, name " Q", "param.q", 0.5f, 8, 0.1f, q, "") \
    KNOB(id##Gain, name " Gain", "param.gain", -12, 12, 0.1f, 0, " dB") \
    KNOB(id##Threshold, name " Threshold", "param.threshold", -80, 0, 1, -20, " dB") \
    KNOB(id##Attack, name " Attack", "param.attack", 1, 100, 1, 10, " ms") \
    KNOB(id##Release, name " Release", "param.release", 10, 500, 1, 100, " ms")
DYNAMIC_BAND(filter, "Dynamic EQ", 60, 1)

SWITCH(fetOn, "FET Compressor", "effect.fetOn")
KNOB(fetThreshold, "FET Threshold", "param.threshold", -48, 0, 1, -18, " dB")
KNOB(fetRatio, "FET Ratio", "param.ratio", 1, 20, 0.1f, 3, ":1")
KNOB(fetAttack, "FET Attack", "param.attack", 1, 100, 1, 20, " ms")
KNOB(fetRelease, "FET Release", "param.release", 5, 500, 1, 50, " ms")
SWITCH(triOn, "Multiband Compressor", "effect.triOn")
KNOB(lowThreshold, "Low Threshold", "param.lowThreshold", -48, 0, 1, -18, " dB")
KNOB(midThreshold, "Mid Threshold", "param.midThreshold", -48, 0, 1, -18, " dB")
KNOB(highThreshold, "High Threshold", "param.highThreshold", -48, 0, 1, -18, " dB")
KNOB(triRatio, "Band Ratio", "param.ratio", 1, 20, 0.1f, 2, ":1")
SWITCH(playOn, "Playback Gain", "effect.playOn")
KNOB(playStrength, "Playback Strength", "param.amount", 0.5f, 3, 0.1f, 1, "x")
KNOB(playMax, "Maximum Playback Gain", "param.maxGain", 1, 10, 0.1f, 2, "x")
KNOB(playLevel, "Playback Level", "param.targetLevel", 30, 100, 1, 100, "%")
SWITCH(lufsOn, "LUFS Targeting", "effect.lufsOn")
KNOB(target, "Target LUFS", "param.targetLoudness", -24, -8, 1, -14, " LUFS")
KNOB(maxGain, "LUFS Max Gain", "param.maxGain", 0, 12, 0.5f, 6, " dB")

SWITCH(systemOn, "Dynamic System", "effect.systemOn")
// Use the full crossover path (X low > 120). Unity side gains cancel both
// Y filters. Strength is mapped to 1 + 20 * strength by DynamicBass.
KNOB(strength, "Dynamic Bass Strength", "param.bassStrength", 0, 100, 1, 3, "%")
KNOB(sideLow, "Dynamic Low Side", "param.lowSide", 0, 100, 1, 90, "%")
KNOB(sideHigh, "Dynamic High Side", "param.highSide", 0, 100, 1, 90, "%")
SWITCH(speakerOn, "Speaker Correction", "effect.speakerOn")
SWITCH(channelOn, "Channel Balance", "effect.channelOn")
KNOB(leftGain, "Left Gain", "param.left", -36, 6, 0.1f, 0, " dB")
KNOB(pan, "Balance", "param.balance", -100, 100, 1, 0, "%")
KNOB(rightGain, "Right Gain", "param.right", -36, 6, 0.1f, 0, " dB")
KNOB(ceiling, "Limiter Ceiling", "effect.ceiling", -10, 0, 0.1f, 0, " dB")

SWITCH(bassAntiPop, "Bass Anti-pop", "param.antiPop")
CHOICE(monoMode, "Mono Bass Mode", "param.mode", "Natural|Pure Bass+|Subwoofer", 0)
SWITCH(monoAntiPop, "Mono Bass Anti-pop", "param.antiPop")
KNOB(reverbDry, "Reverb Dry", "param.dry", 0, 100, 1, 50, "%")
KNOB(imageLow, "Imager Low Crossover", "param.lowSplit", 80, 400, 1, 200, " Hz")
KNOB(imageHigh, "Imager High Crossover", "param.highSplit", 2000, 8000, 1, 4000, " Hz")
CHOICE(lufsSpeed, "LUFS Speed", "param.speed", "Slow|Normal|Fast", 1)
KNOB(xLow, "Dynamic X Low", "param.xLow", 0, 2400, 1, 500, " Hz")
KNOB(yLow, "Dynamic Y Low", "param.yLow", 0, 200, 1, 40, " Hz")
KNOB(yHigh, "Dynamic Y High", "param.yHigh", 0, 300, 1, 80, " Hz")
SWITCH(vheOn, "Headphone Surround", "effect.vheOn")
CHOICE(vheLevel, "Headphone Surround Level", "param.level", "0|1|2|3|4", 0)
SWITCH(irOn, "Convolver", "effect.irOn")
KNOB(irCross, "Convolver Cross Channel", "param.crossMix", 0, 100, 1, 0, "%")
SWITCH(ddcOn, "ViPER DDC", "effect.ddcOn")

// These are different frequency grids, so each gets its own automation bank.
CHOICE(eqBands, "Graphic EQ Bands", "param.bands", "10|15|25|31", 0)
#define EQ_BAND(id, bank, hz, label) KNOB(id, "EQ " #bank " / " #hz " Hz", label, -12, 12, 0.1f, 0, " dB")
EQ_BAND(eq15_1, 15, 25, "25")
EQ_BAND(eq15_2, 15, 40, "40")
EQ_BAND(eq15_3, 15, 63, "63")
EQ_BAND(eq15_4, 15, 100, "100")
EQ_BAND(eq15_5, 15, 160, "160")
EQ_BAND(eq15_6, 15, 250, "250")
EQ_BAND(eq15_7, 15, 400, "400")
EQ_BAND(eq15_8, 15, 630, "630")
EQ_BAND(eq15_9, 15, 1000, "1k")
EQ_BAND(eq15_10, 15, 1600, "1.6k")
EQ_BAND(eq15_11, 15, 2500, "2.5k")
EQ_BAND(eq15_12, 15, 4000, "4k")
EQ_BAND(eq15_13, 15, 6300, "6.3k")
EQ_BAND(eq15_14, 15, 10000, "10k")
EQ_BAND(eq15_15, 15, 16000, "16k")

EQ_BAND(eq25_1, 25, 20, "20")
EQ_BAND(eq25_2, 25, 31.5, "31.5")
EQ_BAND(eq25_3, 25, 40, "40")
EQ_BAND(eq25_4, 25, 50, "50")
EQ_BAND(eq25_5, 25, 80, "80")
EQ_BAND(eq25_6, 25, 100, "100")
EQ_BAND(eq25_7, 25, 125, "125")
EQ_BAND(eq25_8, 25, 160, "160")
EQ_BAND(eq25_9, 25, 250, "250")
EQ_BAND(eq25_10, 25, 315, "315")
EQ_BAND(eq25_11, 25, 400, "400")
EQ_BAND(eq25_12, 25, 500, "500")
EQ_BAND(eq25_13, 25, 800, "800")
EQ_BAND(eq25_14, 25, 1000, "1k")
EQ_BAND(eq25_15, 25, 1250, "1.25k")
EQ_BAND(eq25_16, 25, 1600, "1.6k")
EQ_BAND(eq25_17, 25, 2500, "2.5k")
EQ_BAND(eq25_18, 25, 3150, "3.15k")
EQ_BAND(eq25_19, 25, 4000, "4k")
EQ_BAND(eq25_20, 25, 5000, "5k")
EQ_BAND(eq25_21, 25, 8000, "8k")
EQ_BAND(eq25_22, 25, 10000, "10k")
EQ_BAND(eq25_23, 25, 12500, "12.5k")
EQ_BAND(eq25_24, 25, 16000, "16k")
EQ_BAND(eq25_25, 25, 20000, "20k")

EQ_BAND(eq31_1, 31, 20, "20")
EQ_BAND(eq31_2, 31, 25, "25")
EQ_BAND(eq31_3, 31, 31.5, "31.5")
EQ_BAND(eq31_4, 31, 40, "40")
EQ_BAND(eq31_5, 31, 50, "50")
EQ_BAND(eq31_6, 31, 63, "63")
EQ_BAND(eq31_7, 31, 80, "80")
EQ_BAND(eq31_8, 31, 100, "100")
EQ_BAND(eq31_9, 31, 125, "125")
EQ_BAND(eq31_10, 31, 160, "160")
EQ_BAND(eq31_11, 31, 200, "200")
EQ_BAND(eq31_12, 31, 250, "250")
EQ_BAND(eq31_13, 31, 315, "315")
EQ_BAND(eq31_14, 31, 400, "400")
EQ_BAND(eq31_15, 31, 500, "500")
EQ_BAND(eq31_16, 31, 630, "630")
EQ_BAND(eq31_17, 31, 800, "800")
EQ_BAND(eq31_18, 31, 1000, "1k")
EQ_BAND(eq31_19, 31, 1250, "1.25k")
EQ_BAND(eq31_20, 31, 1600, "1.6k")
EQ_BAND(eq31_21, 31, 2000, "2k")
EQ_BAND(eq31_22, 31, 2500, "2.5k")
EQ_BAND(eq31_23, 31, 3150, "3.15k")
EQ_BAND(eq31_24, 31, 4000, "4k")
EQ_BAND(eq31_25, 31, 5000, "5k")
EQ_BAND(eq31_26, 31, 6300, "6.3k")
EQ_BAND(eq31_27, 31, 8000, "8k")
EQ_BAND(eq31_28, 31, 10000, "10k")
EQ_BAND(eq31_29, 31, 12500, "12.5k")
EQ_BAND(eq31_30, 31, 16000, "16k")
EQ_BAND(eq31_31, 31, 20000, "20k")

#undef EQ_BAND

CHOICE(dynamicBands, "Dynamic EQ Bands", "param.bands", "1|2|3|4|5|6|7|8|9|10", 2)
DYNAMIC_BAND(dyn2, "Dyn 2", 150, 1)
DYNAMIC_BAND(dyn3, "Dyn 3", 400, 1.5f)
DYNAMIC_BAND(dyn4, "Dyn 4", 800, 1)
DYNAMIC_BAND(dyn5, "Dyn 5", 1600, 1)
DYNAMIC_BAND(dyn6, "Dyn 6", 3200, 1)
DYNAMIC_BAND(dyn7, "Dyn 7", 6400, 1)
DYNAMIC_BAND(dyn8, "Dyn 8", 12800, 1)
DYNAMIC_BAND(dyn9, "Dyn 9", 16000, 1)
DYNAMIC_BAND(dyn10, "Dyn 10", 20000, 1)
#undef DYNAMIC_BAND

CHOICE(multiBands, "Compressor Bands", "param.bands", "3|5", 0)
SWITCH(independentRatios, "Independent Ratios", "param.independentRatios")
KNOB(split3a, "3 Band Crossover 1", "param.split1", 20, 19999, 1, 200, " Hz")
KNOB(split3b, "3 Band Crossover 2", "param.split2", 21, 20000, 1, 4000, " Hz")
KNOB(split5a, "5 Band Crossover 1", "param.split1", 20, 19997, 1, 120, " Hz")
KNOB(split5b, "5 Band Crossover 2", "param.split2", 21, 19998, 1, 500, " Hz")
KNOB(split5c, "5 Band Crossover 3", "param.split3", 22, 19999, 1, 4000, " Hz")
KNOB(split5d, "5 Band Crossover 4", "param.split4", 23, 20000, 1, 8000, " Hz")
KNOB(lowMidThreshold, "Low Mid Threshold", "param.lowMidThreshold", -48, 0, 1, -18, " dB")
KNOB(highMidThreshold, "High Mid Threshold", "param.highMidThreshold", -48, 0, 1, -18, " dB")

// Auto knee ignores the ratio, and auto makeup can raise quiet passages.
// Keep both manual. Match the raw ratio to 1/R - 1 at the initial R.
#define COMP_OPTIONS(id, name, slope, maxAttack, maxRelease) \
    KNOB(id##Knee, name " Knee", "param.knee", 0, 12, 0.1f, 0, " dB") \
    SWITCH(id##KneeAuto, name " Auto Knee", "param.autoKnee") \
    KNOB(id##Gain, name " Makeup", "param.makeup", 0, 24, 0.1f, 0, " dB") \
    SWITCH(id##GainAuto, name " Auto Makeup", "param.autoGain") \
    SWITCH(id##AttackAuto, name " Auto Attack", "param.autoAttack") \
    SWITCH(id##ReleaseAuto, name " Auto Release", "param.autoRelease") \
    KNOB(id##KneeMulti, name " Knee Multiplier", "param.kneeFactor", 0, 4, 0.1f, 2, "x") \
    KNOB(id##MaxAttack, name " Max Attack", "param.maxAttack", 1, 100, 1, maxAttack, " ms") \
    KNOB(id##MaxRelease, name " Max Release", "param.maxRelease", 5, 500, 1, maxRelease, " ms") \
    KNOB(id##Crest, name " Crest", "param.crestTime", 5, 300, 1, 100, " ms") \
    KNOB(id##Adapt, name " Adapt", "param.adaptTime", 1, 16, 0.1f, 2, " s") \
    SWITCH(id##NoClip, name " No Clip", "param.noClip") \
    SWITCH(id##Raw, name " Raw Ratio Mode", "param.rawRatio") \
    KNOB(id##Slope, name " Raw Ratio", "param.rawSlope", -2, 0, 0.01f, slope, "")
COMP_OPTIONS(fet, "FET", -0.67f, 80, 100)
#define MULTI_BAND(id, name) \
    SWITCH(id##On, name " Enable", "param.bandOn") \
    KNOB(id##Ratio, name " Ratio", "param.ratio", 1, 20, 0.1f, 2, ":1") \
    KNOB(id##Attack, name " Attack", "param.attack", 1, 100, 1, 1, " ms") \
    KNOB(id##Release, name " Release", "param.release", 5, 500, 1, 100, " ms") \
    COMP_OPTIONS(id, name, -0.5f, 44, 200)
MULTI_BAND(compLow, "Low")
MULTI_BAND(compLowMid, "Low Mid")
MULTI_BAND(compMid, "Mid")
MULTI_BAND(compHighMid, "High Mid")
MULTI_BAND(compHigh, "High")
#undef MULTI_BAND
#undef COMP_OPTIONS
