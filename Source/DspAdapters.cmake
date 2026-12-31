# Keep the pinned submodule clean. Compile only these translation units from
# build-tree copies, using the same headers and classes as the rest of ViPERDSP.
function(replace_dsp_range first after replacement)
    string(FIND "${contents}" "${first}" begin)
    if(after STREQUAL "")
        string(LENGTH "${contents}" end)
    else()
        string(FIND "${contents}" "${after}" end)
    endif()
    if(begin LESS 0 OR end LESS_EQUAL begin)
        message(FATAL_ERROR "Check ViPERDSP adapter for ${src} at ${first}")
    endif()
    string(SUBSTRING "${contents}" 0 ${begin} head)
    string(SUBSTRING "${contents}" ${end} -1 tail)
    set(contents "${head}${replacement}${tail}" PARENT_SCOPE)
endfunction()

# Capture the pinned code after existing behavior fixes but before changing
# the hot loops. Give each reference class a separate name at compile time.
function(add_filter_reference)
    if(NOT VIPER4HOST_TESTS)
        return()
    endif()
    get_filename_component(effect "${rel}" NAME)
    set(ref "${CMAKE_CURRENT_BINARY_DIR}/dsp/reference/${file}")
    file(CONFIGURE OUTPUT "${ref}" CONTENT "#include \"DspPlatform.h\"\n${contents}" @ONLY)
    target_sources(ViPER4HostReference PRIVATE "${ref}")
    target_include_directories(ViPER4HostReference PRIVATE Source "${dir}")
    target_compile_definitions(ViPER4HostReference PRIVATE "${effect}=Reference${effect}")
endfunction()

function(adapt_dsp rel)
    set(src "viper/${rel}.cpp")
    set(path "${CMAKE_CURRENT_SOURCE_DIR}/extern/ViPERDSP/${src}")
    get_filename_component(dir "${path}" DIRECTORY)
    get_filename_component(file "${path}" NAME)
    set(copy "${CMAKE_CURRENT_BINARY_DIR}/dsp/${file}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" contents)
    set(original "${contents}")
    if(rel STREQUAL "effects/LUFSTargeting")
        # SetSpeed only assigns out-of-range values upstream.
        string(REPLACE "if (value < 0) speed_ = 0;" "speed_ = value < 0 ? 0 : value;"
               contents "${contents}")
        add_filter_reference()
        # Re-evaluate the gated mean on block entry and at window boundaries.
        # Keep the gain envelope running at the original sample rate.
        string(REPLACE "    const double gate_threshold ="
            "    double measured_lufs = -70.0;\n    const double gate_threshold =" contents "${contents}")
        replace_dsp_range("        double measured_lufs =" "            double sum ="
            "        if (window_count_ > 0 && (i == 0 || sample_counter_ == 0)) {\n")
        string(REPLACE "pow(10.0, smoothed_gain_db_ / 20.0)"
            "std::exp(smoothed_gain_db_ * (std::numbers::ln10 / 20.0))" contents "${contents}")
        string(PREPEND contents "#include <numbers>\n")
    elseif(rel STREQUAL "effects/DynamicEQ")
        # A 0.1 dB target at partial envelope engagement never exceeds the
        # old 0.1 dB refresh threshold. Resolve tenths of a control step.
        string(REPLACE "kGainChangeThreshold = 0.1f;" "kGainChangeThreshold = 0.01f;"
               contents "${contents}")
        add_filter_reference()
        # Test power against the two ends of the response before computing dB.
        # Keep updating both detectors and filters even for a zero-gain band.
        string(REPLACE "        const float threshold = params_[b].threshold_db;" [=[
        const float threshold = params_[b].threshold_db;
        const double onset = target_gain == 0 ? 0 : std::pow(10.0, threshold / 10.0);
        const double full = onset * std::pow(10.0, kOvershootRangeDb / 10.0);]=]
            contents "${contents}")
        replace_dsp_range("            double rms_linear =" "            const double gain_coeff =" [=[
            const double power = std::max(env_l, env_r);
            double desired_gain_db = 0.0;
            if (target_gain != 0 && power > onset) {
                if (power >= full) {
                    desired_gain_db = target_gain;
                } else {
                    const double overshoot = 10.0 * log10(power) - threshold;
                    desired_gain_db = target_gain * (overshoot / kOvershootRangeDb);
                }
            }

]=])
    elseif(rel STREQUAL "effects/IIRFilter" OR rel STREQUAL "effects/ViPERDDC")
        add_filter_reference()
        # Keep ViPER's coefficients, setters and resets. The stereo processing
        # loops are compiled from FilterProcessing.cpp.
        get_filename_component(effect "${rel}" NAME)
        replace_dsp_range("void ${effect}::Process(" "void ${effect}::Reset()" "")
    elseif(rel STREQUAL "effects/MultibandCompressor")
        replace_dsp_range("void MultibandCompressor::Process(" "void MultibandCompressor::Reset()" "")
        replace_dsp_range("void MultibandCompressor::ConfigureCrossovers()" "" "")
    elseif(rel STREQUAL "effects/StereoImager")
        # Keep the public API and setters. Only the side signal needs filtering.
        replace_dsp_range("void StereoImager::Process(" "void StereoImager::SetEnable(" "")
        replace_dsp_range("void StereoImager::ConfigureCrossovers()" "" "")
    elseif(rel STREQUAL "effects/AnalogX")
        replace_dsp_range("void AnalogX::Process(" "void AnalogX::Reset()" "")
        string(REPLACE "    high_pass_[0].RefreshFilter(" [=[
    for (auto& bank : {&high_pass_, &low_pass_, &peak_})
        for (auto& filter : *bank) filter.Reset();
    high_pass_[0].RefreshFilter(]=] contents "${contents}")
    elseif(rel STREQUAL "ViPER")
        # Processor applies the master gain per sample, then uses ViPER's
        # SoftwareLimiter itself. Keep exactly one lookahead delay in the path.
        replace_dsp_range("        if (frame_scale_ != 1.0) {"
                          "        if (!adaptive_buffer_.PopFrames(buffer.data(), tmp_buf_size))" "")
        # Bass setters are grouped. A moving gain must not restart the
        # anti-pop ramp every block. Mode changes already reset the ramp.
        foreach(group bass bass_mono)
            string(REPLACE "    viper_${group}_.SetAntiPop(p.anti_pop);"
                "    if (!p.anti_pop || !last_applied_.${group}.anti_pop || !last_applied_.${group}.enable)\n        viper_${group}_.SetAntiPop(p.anti_pop);"
                contents "${contents}")
        endforeach()
    elseif(rel STREQUAL "effects/SoftwareLimiter")
        # The peak is over the 256 samples BEFORE the incoming one. Reuse
        # the tree storage for suffix maxima and a running prefix maximum.
        # Leave the gate, gain envelope and delayed output unchanged.
        replace_dsp_range("    const float window_peak =" "    const float target_gain =" [=[
    float& prefix = arr512_[kLookahead];
    if (wi == 0) {
        prefix = 0.0f;
        float peak = 0.0f;
        for (uint32_t i = kLookahead; i-- > 0;) {
            peak = std::max(peak, std::fabs(arr256_[i]));
            arr512_[i] = peak;
        }
    }
    const float window_peak = std::max(prefix, arr512_[wi]);
    prefix = std::max(prefix, std::fabs(sample));

]=])
        replace_dsp_range("    uint32_t node = kLookahead" "    arr256_[wi] = sample;" "")
        string(PREPEND contents "#include <algorithm>\n")
    elseif(rel STREQUAL "effects/ViPERBass" OR rel STREQUAL "effects/ViPERBassMono")
        # Restoring coefficients alone does not clear the low-pass delay elements.
        if(rel STREQUAL "effects/ViPERBass")
            set(clear "biquad_[0].Reset(); biquad_[1].Reset();")
        else()
            set(clear "biquad_.Reset();")
        endif()
        string(REPLACE "polyphase_.Reset();" "polyphase_.Reset();\n    ${clear}" contents "${contents}")
    elseif(rel STREQUAL "effects/VHE")
        # The host submits at most 256 frames. Avoid repeating an 8192-point
        # transform on every partial block of a 4096-tap headphone kernel.
        string(REPLACE "gain, arr_size, 4096);" "gain, arr_size, 128);" contents "${contents}")
        # ViPER also owns a permanently disabled VHE. Don't load kernels
        # for it during transport resets or for intermediate bank settings.
        string(REPLACE "    if (effect_level_ > 4) {"
               "    if (!enable_) return;\n    if (effect_level_ > 4) {" contents "${contents}")
        # Correction prepares each bank by enabling it once before playback.
        # Subsequent switches reset only the history.
        string(REPLACE "if (enable_) {\n            Reset();"
               "if (enable_ && !conv_left_.InstanceUsable()) {\n            Reset();\n        } else if (enable_) {\n            conv_left_.Reset();\n            conv_right_.Reset();"
               contents "${contents}")
    elseif(rel STREQUAL "utils/MinPhaseIIRCoeffs")
        # Allocate the maximum bank once instead of allocating on automation.
        string(REPLACE "delete[] coeffs_;\n    coeffs_ = new double[bands * 4]();"
               "if (!coeffs_) coeffs_ = new double[31 * 4];\n    std::fill_n(coeffs_, bands * 4, 0.0);"
               contents "${contents}")
        string(PREPEND contents "#include <algorithm>\n")
    elseif(rel STREQUAL "utils/Polyphase")
        # Pure Bass+ normally queues 1008 frames and lets shorter requests
        # pass unfiltered until the queue fills. Stream the same 63-tap FIR.
        replace_dsp_range("    if (wave_buffer1_.PushSamples" "void Polyphase::Reset()" [=[
    fir1_.FilterSamplesInterleaved(samples, size, 2);
    fir2_.FilterSamplesInterleaved(samples + 1, size, 2);
    return size;
}

]=])
    elseif(rel STREQUAL "utils/FIR")
        # Retain the last N-1 actual samples, including history across tiny blocks.
        replace_dsp_range("    for (uint32_t i = 0; i < size;" "void FIR::Reset()" [=[
    const auto history = coeffs_size_ - 1;
    auto* data = offset_block_.data();
    for (uint32_t start = 0; start < size; start += block_length_) {
        const auto n = std::min(block_length_, size - start);
        for (uint32_t i = 0; i < n; ++i) {
            data[history + i] = samples[(start + i) * channels];
            float sum = 0;
            for (uint32_t j = 0; j < coeffs_size_; ++j)
                sum += coeffs_[j] * data[history + i - j];
            samples[(start + i) * channels] = sum;
        }
        memmove(data, data + n, history * sizeof(float));
    }
}

]=])
    endif()
    if(contents STREQUAL original)
        message(FATAL_ERROR "Check ViPERDSP adapter for ${src}")
    endif()
    file(CONFIGURE OUTPUT "${copy}" CONTENT "${contents}" @ONLY)
    get_target_property(sources ViPERDSP SOURCES)
    list(REMOVE_ITEM sources "${src}")
    list(APPEND sources "${copy}")
    set_property(TARGET ViPERDSP PROPERTY SOURCES "${sources}")
    set_source_files_properties("${copy}" TARGET_DIRECTORY ViPERDSP PROPERTIES INCLUDE_DIRECTORIES "${dir}")
endfunction()

adapt_dsp(ViPER)
adapt_dsp(effects/IIRFilter)
adapt_dsp(effects/ViPERDDC)
target_sources(ViPERDSP PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source/FilterProcessing.cpp")
adapt_dsp(effects/MultibandCompressor)
adapt_dsp(effects/StereoImager)
adapt_dsp(effects/AnalogX)
target_sources(ViPERDSP PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source/CrossoverProcessing.cpp")
adapt_dsp(effects/DynamicEQ)
adapt_dsp(effects/LUFSTargeting)
adapt_dsp(effects/SoftwareLimiter)
adapt_dsp(effects/VHE)
adapt_dsp(effects/ViPERBass)
adapt_dsp(effects/ViPERBassMono)
adapt_dsp(utils/MinPhaseIIRCoeffs)
adapt_dsp(utils/Polyphase)
adapt_dsp(utils/FIR)
