# Keep the pinned submodule clean. Compile only these translation units from
# build-tree copies, using the same headers and classes as the rest of ViPERDSP.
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
    elseif(rel STREQUAL "effects/DynamicEQ")
        # A 0.1 dB target at partial envelope engagement never exceeds the
        # old 0.1 dB refresh threshold. Resolve tenths of a control step.
        string(REPLACE "kGainChangeThreshold = 0.1f;" "kGainChangeThreshold = 0.01f;"
               contents "${contents}")
    elseif(rel STREQUAL "ViPER")
        # Bass setters are grouped. A moving gain must not restart the
        # anti-pop ramp every block. Mode changes already reset the ramp.
        foreach(group bass bass_mono)
            string(REPLACE "    viper_${group}_.SetAntiPop(p.anti_pop);"
                "    if (!p.anti_pop || !last_applied_.${group}.anti_pop || !last_applied_.${group}.enable)\n        viper_${group}_.SetAntiPop(p.anti_pop);"
                contents "${contents}")
        endforeach()
    elseif(rel STREQUAL "effects/ViPERBass" OR rel STREQUAL "effects/ViPERBassMono")
        # Restoring coefficients alone does not clear the low-pass delay elements.
        if(rel STREQUAL "effects/ViPERBass")
            set(clear "biquad_[0].Reset(); biquad_[1].Reset();")
        else()
            set(clear "biquad_.Reset();")
        endif()
        string(REPLACE "polyphase_.Reset();" "polyphase_.Reset();\n    ${clear}" contents "${contents}")
    elseif(rel STREQUAL "effects/VHE")
        # All five kernels are prepared in advance. Enabling a bank needs
        # only a history reset, not another kernel load on the audio thread.
        string(REPLACE "if (enable_) {\n            Reset();"
               "if (enable_) {\n            conv_left_.Reset();\n            conv_right_.Reset();"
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
        string(FIND "${contents}" "    if (wave_buffer1_.PushSamples" begin)
        string(FIND "${contents}" "void Polyphase::Reset()" end)
        string(SUBSTRING "${contents}" 0 ${begin} head)
        string(SUBSTRING "${contents}" ${end} -1 tail)
        set(contents "${head}    fir1_.FilterSamplesInterleaved(samples, size, 2);
    fir2_.FilterSamplesInterleaved(samples + 1, size, 2);
    return size;
}

${tail}")
    elseif(rel STREQUAL "utils/FIR")
        # Retain the last N-1 actual samples, including history across tiny blocks.
        string(FIND "${contents}" "    for (uint32_t i = 0; i < size;" begin)
        string(FIND "${contents}" "void FIR::Reset()" end)
        string(SUBSTRING "${contents}" 0 ${begin} head)
        string(SUBSTRING "${contents}" ${end} -1 tail)
        set(contents "${head}    const auto history = coeffs_size_ - 1;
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

${tail}")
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
adapt_dsp(effects/DynamicEQ)
adapt_dsp(effects/LUFSTargeting)
adapt_dsp(effects/VHE)
adapt_dsp(effects/ViPERBass)
adapt_dsp(effects/ViPERBassMono)
adapt_dsp(utils/MinPhaseIIRCoeffs)
adapt_dsp(utils/Polyphase)
adapt_dsp(utils/FIR)
