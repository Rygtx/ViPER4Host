// ID, host name, display name, then range / choices and default (in display units).
// See Defaults.md for the app values, DSP conversions and audition tests.
SWITCH(bypass, "Bypass", "旁路")
KNOB(mix, "Mix", "干湿比", 0, 100, 1, 100, "%")
KNOB(output, "Output", "输出增益", -36, 6, 0.1f, 0, " dB")

SWITCH(bassOn, "ViPER Bass", "低音增强")
CHOICE(bassMode, "Bass Mode", "模式", "Natural|Pure Bass+|Subwoofer", 0)
KNOB(bassFreq, "Bass Frequency", "频率", 15, 150, 1, 60, " Hz")
KNOB(bassGain, "Bass Amount", "强度", 0.5f, 10, 0.1f, 0.5f, "x")
SWITCH(clarityOn, "ViPER Clarity", "清晰度")
CHOICE(clarityMode, "Clarity Mode", "模式", "Natural|Ozone|XHiFi", 0)
KNOB(clarityGain, "Clarity Amount", "清晰度", 0, 4.5f, 0.05f, 0.5f, "x")
SWITCH(tubeOn, "Tube Simulator", "电子管")
CHOICE(tubeType, "Tube Model", "管型", "12AX7|12AU7|6N1P", 0)
KNOB(tubeDrive, "Tube Drive", "驱动", 0, 100, 1, 50, "%")
KNOB(tubeMix, "Tube Mix", "混合", 0, 100, 1, 30, "%")
SWITCH(reverbOn, "Reverb", "混响")
// CRevModel's active settings (0.167 wet, rounded to 1% steps) with the
// Reverberation wrapper's unity dry path. The wrapper starts with no wet signal.
KNOB(room, "Reverb Room Size", "房间", 0, 100, 1, 50, "%")
KNOB(damp, "Reverb Damping", "阻尼", 0, 100, 1, 50, "%")
KNOB(width, "Reverb Width", "宽度", 0, 100, 1, 100, "%")
KNOB(wet, "Reverb Wet", "湿声", 0, 100, 1, 17, "%")

SWITCH(monoOn, "Mono Bass", "单声道低音")
KNOB(monoFreq, "Mono Bass Frequency", "频率", 15, 150, 1, 60, " Hz")
KNOB(monoGain, "Mono Bass Gain", "强度", 0.5f, 10, 0.1f, 0.5f, "x")
SWITCH(psyOn, "Psychoacoustic Bass", "心理声学低音")
KNOB(psyCut, "Harmonic Cutoff", "截止", 60, 150, 1, 80, " Hz")
KNOB(psyIntensity, "Harmonic Intensity", "强度", 0, 100, 1, 50, "%")
KNOB(psyOrder, "Harmonic Order", "阶数", 2, 5, 1, 3, "")
KNOB(psyOriginal, "Original Bass", "原声", 0, 100, 1, 100, "%")
SWITCH(spectrumOn, "Spectrum Extension", "频谱扩展")
KNOB(spectrumFreq, "Spectrum Reference", "参考频率", 2200, 8200, 10, 7600, " Hz")
KNOB(exciter, "Harmonic Exciter", "激励", 0, 6, 0.1f, 1, "x")
SWITCH(analogOn, "Analog X", "模拟音色")
CHOICE(analogMode, "Analog Model", "模型", "Light|Classic|Deep", 0)

SWITCH(fieldOn, "Field Surround", "声场环绕")
KNOB(widen, "Field Widening", "展宽", 0, 8, 0.1f, 0, "x")
KNOB(centre, "Field Centre", "中央", 1, 2, 0.01f, 1, "x")
KNOB(depth, "Field Depth", "纵深", 200, 950, 10, 200, "")
SWITCH(diffOn, "Differential Surround", "差分环绕")
CHOICE(diffSide, "Delayed Channel", "延迟声道", "Right|Left", 0)
KNOB(delayMs, "Differential Delay", "延迟", 1, 20, 0.1f, 5, " ms")
KNOB(diffWet, "Differential Wet", "混合", 0, 100, 1, 100, "%")
KNOB(diffLP, "Differential Lowpass", "低通", 0, 20000, 100, 0, " Hz")
SWITCH(imageOn, "Stereo Imager", "立体声宽度")
KNOB(lowWidth, "Low Width", "低频", 0, 200, 1, 100, "%")
KNOB(midWidth, "Mid Width", "中频", 0, 200, 1, 100, "%")
KNOB(highWidth, "High Width", "高频", 0, 200, 1, 100, "%")
SWITCH(cureOn, "Cure Crossfeed", "耳机串音")
CHOICE(curePreset, "Cure Crossfeed Mode", "串音模式", "650 / 95|700 / 60|700 / 45", 0)

SWITCH(eqOn, "Graphic EQ", "图形均衡器")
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
SWITCH(dynamicEqOn, "Dynamic EQ", "动态均衡")
// Both apps start at 60/150/400 Hz, then double the previous frequency.
// Leave room for a tenth handle instead of landing on 20 kHz twice.
#define DYNAMIC_BAND(id, name, hz, q) \
    CHOICE(id##Type, name " Shape", "类型", "Peak|Low shelf|High shelf", 0) \
    KNOB(id##Freq, name " Frequency", "频率", 20, 20000, 1, hz, " Hz") \
    KNOB(id##Q, name " Q", "Q 值", 0.5f, 8, 0.1f, q, "") \
    KNOB(id##Gain, name " Gain", "增益", -12, 12, 0.1f, 0, " dB") \
    KNOB(id##Threshold, name " Threshold", "阈值", -80, 0, 1, -20, " dB") \
    KNOB(id##Attack, name " Attack", "启动", 1, 100, 1, 10, " ms") \
    KNOB(id##Release, name " Release", "释放", 10, 500, 1, 100, " ms")
DYNAMIC_BAND(filter, "Dynamic EQ", 60, 1)

SWITCH(fetOn, "FET Compressor", "FET 压缩")
KNOB(fetThreshold, "FET Threshold", "阈值", -48, 0, 1, -18, " dB")
KNOB(fetRatio, "FET Ratio", "压缩比", 1, 20, 0.1f, 3, ":1")
KNOB(fetAttack, "FET Attack", "启动", 1, 100, 1, 20, " ms")
KNOB(fetRelease, "FET Release", "释放", 5, 500, 1, 50, " ms")
SWITCH(triOn, "Multiband Compressor", "多段压缩")
KNOB(lowThreshold, "Low Threshold", "低频阈值", -48, 0, 1, -18, " dB")
KNOB(midThreshold, "Mid Threshold", "中频阈值", -48, 0, 1, -18, " dB")
KNOB(highThreshold, "High Threshold", "高频阈值", -48, 0, 1, -18, " dB")
KNOB(triRatio, "Band Ratio", "压缩比", 1, 20, 0.1f, 2, ":1")
SWITCH(playOn, "Playback Gain", "回放增益")
KNOB(playStrength, "Playback Strength", "强度", 0.5f, 3, 0.1f, 1, "x")
KNOB(playMax, "Maximum Playback Gain", "最大增益", 1, 10, 0.1f, 2, "x")
KNOB(playLevel, "Playback Level", "目标电平", 30, 100, 1, 100, "%")
SWITCH(lufsOn, "LUFS Targeting", "响度控制")
KNOB(target, "Target LUFS", "目标响度", -24, -8, 1, -14, " LUFS")
KNOB(maxGain, "LUFS Max Gain", "最大增益", 0, 12, 0.5f, 6, " dB")

SWITCH(systemOn, "Dynamic System", "动态低音")
// Use the full crossover path (X low > 120). Unity side gains cancel both
// Y filters. Strength is mapped to 1 + 20 * strength by DynamicBass.
KNOB(strength, "Dynamic Bass Strength", "低音强度", 0, 100, 1, 3, "%")
KNOB(sideLow, "Dynamic Low Side", "低频侧增益", 0, 100, 1, 90, "%")
KNOB(sideHigh, "Dynamic High Side", "高频侧增益", 0, 100, 1, 90, "%")
SWITCH(speakerOn, "Speaker Correction", "扬声器校正")
SWITCH(channelOn, "Channel Balance", "声道平衡")
KNOB(leftGain, "Left Gain", "左声道", -36, 6, 0.1f, 0, " dB")
KNOB(pan, "Balance", "平衡", -100, 100, 1, 0, "%")
KNOB(rightGain, "Right Gain", "右声道", -36, 6, 0.1f, 0, " dB")
KNOB(ceiling, "Limiter Ceiling", "限幅上限", -10, 0, 0.1f, 0, " dB")

SWITCH(bassAntiPop, "Bass Anti-pop", "防爆音")
CHOICE(monoMode, "Mono Bass Mode", "模式", "Natural|Pure Bass+|Subwoofer", 0)
SWITCH(monoAntiPop, "Mono Bass Anti-pop", "防爆音")
KNOB(reverbDry, "Reverb Dry", "干声", 0, 100, 1, 50, "%")
KNOB(imageLow, "Imager Low Crossover", "低分频", 80, 400, 1, 200, " Hz")
KNOB(imageHigh, "Imager High Crossover", "高分频", 2000, 8000, 1, 4000, " Hz")
CHOICE(lufsSpeed, "LUFS Speed", "速度", "Slow|Normal|Fast", 1)
KNOB(xLow, "Dynamic X Low", "X 低频", 0, 2400, 1, 500, " Hz")
KNOB(xHigh, "Dynamic X High", "X 高频", 0, 12000, 1, 5600, " Hz")
KNOB(yLow, "Dynamic Y Low", "Y 低频", 0, 200, 1, 40, " Hz")
KNOB(yHigh, "Dynamic Y High", "Y 高频", 0, 300, 1, 80, " Hz")
SWITCH(vheOn, "Headphone Surround", "耳机环绕")
CHOICE(vheLevel, "Headphone Surround Level", "等级", "0|1|2|3|4", 0)
SWITCH(irOn, "Convolver", "卷积")
KNOB(irCross, "Convolver Cross Channel", "交叉混合", 0, 100, 1, 0, "%")
SWITCH(ddcOn, "ViPER DDC", "耳机校正")

// These are different frequency grids, so each gets its own automation bank.
CHOICE(eqBands, "Graphic EQ Bands", "段数", "10|15|25|31", 0)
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

CHOICE(dynamicBands, "Dynamic EQ Bands", "段数", "1|2|3|4|5|6|7|8|9|10", 2)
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

CHOICE(multiBands, "Compressor Bands", "段数", "3|5", 0)
SWITCH(independentRatios, "Independent Ratios", "独立压缩比")
KNOB(split3a, "3 Band Crossover 1", "分频 1", 20, 19999, 1, 200, " Hz")
KNOB(split3b, "3 Band Crossover 2", "分频 2", 21, 20000, 1, 4000, " Hz")
KNOB(split5a, "5 Band Crossover 1", "分频 1", 20, 19997, 1, 120, " Hz")
KNOB(split5b, "5 Band Crossover 2", "分频 2", 21, 19998, 1, 500, " Hz")
KNOB(split5c, "5 Band Crossover 3", "分频 3", 22, 19999, 1, 4000, " Hz")
KNOB(split5d, "5 Band Crossover 4", "分频 4", 23, 20000, 1, 8000, " Hz")
KNOB(lowMidThreshold, "Low Mid Threshold", "中低阈值", -48, 0, 1, -18, " dB")
KNOB(highMidThreshold, "High Mid Threshold", "中高阈值", -48, 0, 1, -18, " dB")

// Auto knee ignores the ratio, and auto makeup can raise quiet passages.
// Keep both manual. Match the raw ratio to 1/R - 1 at the initial R.
#define COMP_OPTIONS(id, name, slope, maxAttack, maxRelease) \
    KNOB(id##Knee, name " Knee", "拐点宽度", 0, 12, 0.1f, 0, " dB") \
    SWITCH(id##KneeAuto, name " Auto Knee", "自动拐点") \
    KNOB(id##Gain, name " Makeup", "补偿增益", 0, 24, 0.1f, 0, " dB") \
    SWITCH(id##GainAuto, name " Auto Makeup", "自动补偿") \
    SWITCH(id##AttackAuto, name " Auto Attack", "自动启动") \
    SWITCH(id##ReleaseAuto, name " Auto Release", "自动释放") \
    KNOB(id##KneeMulti, name " Knee Multiplier", "拐点倍率", 0, 4, 0.1f, 2, "x") \
    KNOB(id##MaxAttack, name " Max Attack", "最大启动", 1, 100, 1, maxAttack, " ms") \
    KNOB(id##MaxRelease, name " Max Release", "最大释放", 5, 500, 1, maxRelease, " ms") \
    KNOB(id##Crest, name " Crest", "峰均时间", 5, 300, 1, 100, " ms") \
    KNOB(id##Adapt, name " Adapt", "自适应", 1, 16, 0.1f, 2, " s") \
    SWITCH(id##NoClip, name " No Clip", "防削波") \
    SWITCH(id##Raw, name " Raw Ratio Mode", "原始比率") \
    KNOB(id##Slope, name " Raw Ratio", "比率系数", -2, 0, 0.01f, slope, "")
COMP_OPTIONS(fet, "FET", -0.67f, 80, 100)
#define MULTI_BAND(id, name) \
    SWITCH(id##On, name " Enable", "本段压缩") \
    KNOB(id##Ratio, name " Ratio", "压缩比", 1, 20, 0.1f, 2, ":1") \
    KNOB(id##Attack, name " Attack", "启动", 1, 100, 1, 1, " ms") \
    KNOB(id##Release, name " Release", "释放", 5, 500, 1, 100, " ms") \
    COMP_OPTIONS(id, name, -0.5f, 44, 200)
MULTI_BAND(compLow, "Low")
MULTI_BAND(compLowMid, "Low Mid")
MULTI_BAND(compMid, "Mid")
MULTI_BAND(compHighMid, "High Mid")
MULTI_BAND(compHigh, "High")
#undef MULTI_BAND
#undef COMP_OPTIONS
