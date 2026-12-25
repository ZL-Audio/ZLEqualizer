// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <array>
#include <cmath>
#include <cstddef>

#include <juce_audio_processors/juce_audio_processors.h>

namespace zlp {
    inline constexpr int kVersionHint = 1;

#ifdef ZL_EQ_BAND_NUM
    inline constexpr size_t kBandNum = ZL_EQ_BAND_NUM;
#else
    inline constexpr size_t kBandNum = 24;
#endif

    enum FilterStatus {
        kOff, kBypass, kOn
    };

    enum FilterStereo {
        kStereo, kLeft, kRight, kMid, kSide
    };

    enum FilterStructure {
        kMinimum, kSVF, kParallel, kMatched, kMixed, kZero
    };

    template <typename FloatType>
    inline juce::NormalisableRange<FloatType> getLogMidRange(
        const FloatType x_min, const FloatType x_max, const FloatType x_mid, const FloatType x_interval) {
        const FloatType rng1{std::log(x_mid / x_min) * FloatType(2)};
        const FloatType rng2{std::log(x_max / x_mid) * FloatType(2)};
        auto result_range = juce::NormalisableRange<FloatType>{
            x_min, x_max,
            [=](FloatType, FloatType, const FloatType v) {
                return v < FloatType(.5) ? std::exp(v * rng1) * x_min : std::exp((v - FloatType(.5)) * rng2) * x_mid;
            },
            [=](FloatType, FloatType, const FloatType v) {
                return v < x_mid ? std::log(v / x_min) / rng1 : FloatType(.5) + std::log(v / x_mid) / rng2;
            },
            [=](FloatType, FloatType, const FloatType v) {
                const FloatType x = x_min + x_interval * std::round((v - x_min) / x_interval);
                return x <= x_min ? x_min : (x >= x_max ? x_max : x);
            }
        };
        result_range.interval = x_interval;
        return result_range;
    }

    template <typename FloatType>
    inline juce::NormalisableRange<FloatType> getLogMidRangeShift(
        const FloatType x_min, const FloatType x_max, const FloatType x_mid,
        const FloatType x_interval, const FloatType shift) {
        const auto range = getLogMidRange<FloatType>(x_min, x_max, x_mid, x_interval);
        auto result_range = juce::NormalisableRange<FloatType>{
            x_min + shift, x_max + shift,
            [=](FloatType, FloatType, const FloatType v) {
                return range.convertFrom0to1(v) + shift;
            },
            [=](FloatType, FloatType, const FloatType v) {
                return range.convertTo0to1(v - shift);
            },
            [=](FloatType, FloatType, const FloatType v) {
                return range.snapToLegalValue(v - shift) + shift;
            }
        };
        result_range.interval = x_interval;
        return result_range;
    }

    struct ParameterDefaults {
        static constexpr bool kIsMeta = false;
    };

    template <class T>
    class FloatParameters : public ParameterDefaults {
    public:
        static const juce::RangedAudioParameter& getDefinition() {
            static const juce::String name{T::kName};
            static const juce::AudioParameterFloat definition{
                {T::kID, kVersionHint}, name, T::kRange, T::kDefaultV,
                juce::AudioParameterFloatAttributes{}.withLabel(name).withMeta(T::kIsMeta)
            };
            return definition;
        }

        inline static float convertTo01(const float x) {
            return T::kRange.convertTo0to1(x);
        }
    };

    template <class T>
    class BoolParameters : public ParameterDefaults {
    public:
        static const juce::RangedAudioParameter& getDefinition() {
            static const juce::String name{T::kName};
            static const juce::AudioParameterBool definition{
                {T::kID, kVersionHint}, name, T::kDefaultV,
                juce::AudioParameterBoolAttributes{}.withLabel(name).withMeta(T::kIsMeta)
            };
            return definition;
        }

        inline static float convertTo01(const bool x) {
            return x ? 1.f : 0.f;
        }
    };

    template <class T>
    class ChoiceParameters : public ParameterDefaults {
    public:
        static const juce::RangedAudioParameter& getDefinition() {
            static const juce::String name{T::kName};
            static const juce::AudioParameterChoice definition{
                {T::kID, kVersionHint}, name, T::kChoices, T::kDefaultI,
                juce::AudioParameterChoiceAttributes{}.withLabel(name).withMeta(T::kIsMeta)
            };
            return definition;
        }

        inline static float convertTo01(const int x) {
            return static_cast<float>(x) / static_cast<float>(T::kChoices.size() - 1);
        }
    };

    // global parameters
    class PFilterStructure : public ChoiceParameters<PFilterStructure> {
    public:
        static constexpr auto kID = "total_filter_structure";
        static constexpr auto kName = "Filter Structure";
        inline static const auto kChoices = juce::StringArray{
            "Minimum Phase", "State Variable", "Parallel",
            "Matched Phase", "Mixed Phase", "Zero Phase"
        };
        static constexpr int kDefaultI = 0;
    };

    class PExtSide : public BoolParameters<PExtSide> {
    public:
        static constexpr auto kID = "total_external_side";
        static constexpr auto kName = "External Side";
        static constexpr auto kDefaultV = false;
    };

    class PBypass : public ChoiceParameters<PBypass> {
    public:
        static constexpr auto kID = "total_bypass";
        static constexpr auto kName = "Bypass";
        inline static const auto kChoices = juce::StringArray{
            "On", "Bypass"
        };
        static constexpr int kDefaultI = 0;
    };

    class POutputGain : public FloatParameters<POutputGain> {
    public:
        static constexpr auto kID = "total_output_gain";
        static constexpr auto kName = "Output Gain";
        inline static const auto kRange = juce::NormalisableRange<float>(-30.f, 30.f, .01f);
        static constexpr auto kDefaultV = 0.f;
    };

    class PGainScale : public FloatParameters<PGainScale> {
    public:
        static constexpr auto kID = "total_gain_scale";
        static constexpr auto kName = "Gain Scale";
        inline static const auto kRange = juce::NormalisableRange<float>(-100.f, 200.f, .1f);
        static constexpr auto kDefaultV = 100.f;
    };

    class PAutoGain : public ChoiceParameters<PAutoGain> {
    public:
        static constexpr auto kID = "total_auto_gain";
        static constexpr auto kName = "Auto Gain";
        inline static const auto kChoices = juce::StringArray{
            "Off", "On"
        };
        static constexpr int kDefaultI = 0;
    };

    class PStaticGain : public ChoiceParameters<PStaticGain> {
    public:
        static constexpr auto kID = "total_static_gain";
        static constexpr auto kName = "Static Gain";
        inline static const auto kChoices = juce::StringArray{
            "Off", "On"
        };
        static constexpr int kDefaultI = 0;
    };

    class PPhaseFlip : public ChoiceParameters<PPhaseFlip> {
    public:
        static constexpr auto kID = "total_phase_flip";
        static constexpr auto kName = "Phase Flip";
        inline static const auto kChoices = juce::StringArray{
            "Off", "On"
        };
        static constexpr int kDefaultI = 0;
    };

    class PLookahead : public FloatParameters<PLookahead> {
    public:
        static constexpr auto kID = "total_lookahead";
        static constexpr auto kName = "Lookahead";
        inline static const auto kRange = getLogMidRangeShift(2.f, 22.f, 7.f, 0.01f, -2.f);
        static constexpr auto kDefaultV = 0.f;
    };

    class POutputStereo : public ChoiceParameters<POutputStereo> {
    public:
        static constexpr auto kID = "total_output_stereo";
        static constexpr auto kName = "Output Stereo";
        inline static const auto kChoices = juce::StringArray{"Stereo", "Left", "Right", "Mid", "Side"};
        static constexpr int kDefaultI = FilterStereo::kStereo;
    };

    // band filter
    class PFilterStatus : public ChoiceParameters<PFilterStatus> {
    public:
        static constexpr auto kID = "filter_status";
        static constexpr auto kName = "Filter Status";
        inline static const auto kChoices = juce::StringArray{
            "Off", "Bypass", "On"
        };
        static constexpr int kDefaultI = 0;
    };

    class PFilterType : public ChoiceParameters<PFilterType> {
    public:
        static constexpr bool kIsMeta = true;
        static constexpr auto kID = "filter_type";
        static constexpr auto kName = "Filter Type";
        inline static const auto kChoices = juce::StringArray{
            "Peak", "Low Shelf", "Low Pass",
            "High Shelf", "High Pass", "Notch",
            "Band Pass", "Tilt Shelf", "Flat Tilt",
            "All Pass", "Flat Gain"
        };
        static constexpr int kDefaultI = 0;
    };

    class POrder : public ChoiceParameters<POrder> {
    public:
        static constexpr auto kID = "order";
        static constexpr auto kName = "Order";
        inline static const auto kChoices = juce::StringArray{
            "6 dB/oct", "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct"
        };
        static constexpr int kDefaultI = 1;
        static constexpr std::array<size_t, 7> kOrderArray{1, 2, 4, 6, 8, 12, 16};

        static constexpr size_t convertToIdx(const size_t order) {
            for (size_t i = 0; i < kOrderArray.size(); ++i) {
                if (kOrderArray[i] == order) {
                    return i;
                }
            }
            return 0;
        }
    };

    class PLRMode : public ChoiceParameters<PLRMode> {
    public:
        static constexpr auto kID = "lr_mode";
        static constexpr auto kName = "LRMode";
        inline static const auto kChoices = juce::StringArray{"Stereo", "Left", "Right", "Mid", "Side"};
        static constexpr int kDefaultI = 0;
    };

    class PFreq : public FloatParameters<PFreq> {
    public:
        static constexpr bool kIsMeta = true;
        static constexpr auto kID = "freq";
        static constexpr auto kName = "Freq";
        inline static const auto kRange = getLogMidRange(10.f, 160000.f, 1000.f, 0.1f);
        static constexpr auto kDefaultV = 1000.f;
    };

    class PGain : public FloatParameters<PGain> {
    public:
        static constexpr auto kID = "gain";
        static constexpr auto kName = "Gain";
        inline static const auto kRange = juce::NormalisableRange<float>(-30, 30, .01f);
        static constexpr auto kDefaultV = 0.f;
    };

    class PTargetGain : public FloatParameters<PTargetGain> {
    public:
        static constexpr auto kID = "target_gain";
        static constexpr auto kName = "Target Gain";
        inline static const auto kRange = juce::NormalisableRange<float>(-30, 30, .01f);
        static constexpr auto kDefaultV = 0.f;
    };

    class PQ : public FloatParameters<PQ> {
    public:
        static constexpr bool kIsMeta = true;
        static constexpr auto kID = "q";
        static constexpr auto kName = "Q";
        inline static const auto kRange = getLogMidRange(0.025f, 25.f, 0.707f, 0.001f);
        static constexpr auto kDefaultV = 0.707f;
    };

    // dynamics
    class PDynamicON : public BoolParameters<PDynamicON> {
    public:
        static constexpr auto kID = "dynamic_on";
        static constexpr auto kName = "Dynamic ON";
        static constexpr auto kDefaultV = false;
    };

    class PDynamicBypass : public BoolParameters<PDynamicBypass> {
    public:
        static constexpr auto kID = "dynamic_bypass";
        static constexpr auto kName = "Dynamic Bypass";
        static constexpr auto kDefaultV = false;
    };

    class PThresholdReference : public ChoiceParameters<PThresholdReference> {
    public:
        static constexpr auto kID = "threshold_reference";
        static constexpr auto kName = "Threshold Reference";
        inline static const auto kChoices = juce::StringArray{"Abs", "Rel"};
        static constexpr int kDefaultI = 0;
    };

    class PThresholdMode : public ChoiceParameters<PThresholdMode> {
    public:
        static constexpr auto kID = "threshold_mode";
        static constexpr auto kName = "Threshold Mode";
        inline static const auto kChoices = juce::StringArray{"Manual", "Auto"};
        static constexpr int kDefaultI = 1;
    };

    class PAbsoluteThreshold : public FloatParameters<PAbsoluteThreshold> {
    public:
        static constexpr auto kID = "absolute_threshold";
        static constexpr auto kName = "Absolute Threshold (dB)";
        inline static const auto kRange = juce::NormalisableRange<float>(-80.f, 0.f, 0.1f);
        static constexpr auto kDefaultV = -40.f;
    };

    class PRelativeThreshold : public FloatParameters<PRelativeThreshold> {
    public:
        static constexpr auto kID = "relative_threshold";
        static constexpr auto kName = "Relative Threshold (dB)";
        inline static const auto& kRange = PAbsoluteThreshold::kRange;
        static constexpr auto kDefaultV = -10.f;
    };

    class PAutoThresholdOffset : public FloatParameters<PAutoThresholdOffset> {
    public:
        static constexpr auto kID = "auto_threshold_offset";
        static constexpr auto kName = "Auto Threshold Offset (dB)";
        inline static const auto kRange = juce::NormalisableRange<float>(-12.f, 12.f, 0.1f);
        static constexpr auto kDefaultV = 0.f;
    };

    class PKneeW : public FloatParameters<PKneeW> {
    public:
        static constexpr auto kID = "knee_width";
        static constexpr auto kName = "Knee Width";
        inline static const auto kRange = getLogMidRangeShift(1.f, 33.f, 9.f, 0.01f, -1.f);
        static constexpr auto kDefaultV = 8.f;
    };

    class PAutoKneeScale : public FloatParameters<PAutoKneeScale> {
    public:
        static constexpr auto kID = "auto_knee_scale";
        static constexpr auto kName = "Auto Knee Scale (%)";
        inline static const auto kRange = juce::NormalisableRange<float>(0.f, 200.f, .1f);
        static constexpr auto kDefaultV = 100.f;
    };

    class PAttack : public FloatParameters<PAttack> {
    public:
        static constexpr auto kID = "attack";
        static constexpr auto kName = "Attack";
        inline static const auto kRange = getLogMidRangeShift(20.f, 1020.f, 120.f, 0.01f, -20.f);
        static constexpr auto kDefaultV = 100.f;
    };

    class PRelease : public FloatParameters<PRelease> {
    public:
        static constexpr auto kID = "release";
        static constexpr auto kName = "Release";
        inline static const auto kRange = getLogMidRangeShift(100.f, 5100.f, 600.f, 0.01f, -100.f);
        static constexpr auto kDefaultV = 500.f;
    };

    // side-chain routing
    class PSideLRMode : public ChoiceParameters<PSideLRMode> {
    public:
        static constexpr auto kID = "side_lr_mode";
        static constexpr auto kName = "Side Stereo Mode";
        inline static const auto& kChoices = PLRMode::kChoices;
        static constexpr int kDefaultI = FilterStereo::kStereo;
    };

    class PSideLink : public BoolParameters<PSideLink> {
    public:
        static constexpr bool kIsMeta = true;
        static constexpr auto kID = "side_link";
        static constexpr auto kName = "Side Link";
        static constexpr auto kDefaultV = false;
    };

    // dynamic RMS and smoothing
    class PDynamicRMSLength : public FloatParameters<PDynamicRMSLength> {
    public:
        static constexpr auto kID = "dynamic_rms_length";
        static constexpr auto kName = "Dynamic RMS Length";
        inline static const auto kRange = getLogMidRangeShift(4.f, 44.f, 14.f, 0.1f, -4.f);
        static constexpr auto kDefaultV = 0.f;
    };

    class PDynamicRMSMix : public FloatParameters<PDynamicRMSMix> {
    public:
        static constexpr auto kID = "dynamic_rms_mix";
        static constexpr auto kName = "Dynamic RMS Mix";
        inline static const auto kRange = juce::NormalisableRange<float>(0.f, 100.f, .1f);
        static constexpr auto kDefaultV = 50.f;
    };

    class PDynamicSmooth : public FloatParameters<PDynamicSmooth> {
    public:
        static constexpr auto kID = "dynamic_smooth";
        static constexpr auto kName = "Dynamic Smooth";
        inline static const auto kRange = juce::NormalisableRange<float>(0.f, 100.f, .1f);
        static constexpr auto kDefaultV = 100.f;
    };

    // side-chain filter
    class PSideFilterType : public ChoiceParameters<PSideFilterType> {
    public:
        static constexpr auto kID = "side_filter_type";
        static constexpr auto kName = "Side Filter Type";
        inline static const auto kChoices = juce::StringArray{
            "BP", "LP", "HP", "AL"
        };
        static constexpr int kAllI = 3;
        static constexpr int kDefaultI = 0;
    };

    class PSideOrder : public ChoiceParameters<PSideOrder> {
    public:
        static constexpr auto kID = "side_order";
        static constexpr auto kName = "Side Order";
        inline static const auto& kChoices = POrder::kChoices;
        static constexpr int kDefaultI = 1;
        static constexpr auto& kOrderArray = POrder::kOrderArray;
    };

    class PSideFreq : public FloatParameters<PSideFreq> {
    public:
        static constexpr auto kID = "side_freq";
        static constexpr auto kName = "Side Freq";
        inline static const auto& kRange = PFreq::kRange;
        static constexpr auto kDefaultV = 1000.f;
    };

    class PSideQ : public FloatParameters<PSideQ> {
    public:
        static constexpr auto kID = "side_q";
        static constexpr auto kName = "Side Q";
        inline static const auto& kRange = PQ::kRange;
        static constexpr auto kDefaultV = 0.707f;
    };

    // pass scale
    class PPassScaleON : public BoolParameters<PPassScaleON> {
    public:
        static constexpr auto kID = "pass_scale_on";
        static constexpr auto kName = "Pass Scale ON";
        static constexpr auto kDefaultV = false;
    };

    class PPassScaleV : public FloatParameters<PPassScaleV> {
    public:
        static constexpr auto kID = "pass_scale_v";
        static constexpr auto kName = "Pass Scale (%)";
        inline static const auto kRange = juce::NormalisableRange<float>(0.f, 100.f, .1f);
        static constexpr auto kDefaultV = 100.f;
    };

    juce::AudioProcessorValueTreeState::ParameterLayout getParameterLayout();
}
