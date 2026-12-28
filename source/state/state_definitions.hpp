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
#include <string>
#include <string_view>
#include <utility>

#include <juce_audio_processors/juce_audio_processors.h>

#include "../juce_helper/parameter.hpp"

namespace zlstate {
    using zljuce::ChoiceParameters;
    using zljuce::FloatParameters;
    using zljuce::kVersionHint;

    struct MonoInputs {
        bool main{false};
        bool side{false};
    };

#ifdef ZL_EQ_BAND_NUM
    inline constexpr size_t kBandNum = ZL_EQ_BAND_NUM;
#else
    inline constexpr size_t kBandNum = 24;
#endif

    // non-automatable parameters
    template <class T>
    using NABoolParameters = zljuce::BoolParameters<T, false>;

    template <class T>
    using NAChoiceParameters = ChoiceParameters<T, false>;

    template <class T>
    using NAFloatParameters = FloatParameters<T, false>;

    class PEQMaxDB : public NAChoiceParameters<PEQMaxDB> {
    public:
        static constexpr auto kID = "eq_max_db";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Min", "Default", "Max"
        };
        static constexpr std::array kDBs = {6.f, 12.f, 30.f};
        static constexpr int kDefaultI = 1;
    };

    class PFFTTopDB : public NAChoiceParameters<PFFTTopDB> {
    public:
        static constexpr auto kID = "fft_top_db";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "6", "0", "-6", "-12", "-18", "-24", "-36"
        };
        static constexpr std::array kDBs = {6.f, 0.f, -6.f, -12.f, -18.f, -24.f, -36.f};
        static constexpr int kDefaultI = 1;
    };

    class PFFTMinDB : public NAChoiceParameters<PFFTMinDB> {
    public:
        static constexpr auto kID = "fft_min_db";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "-60", "-72", "-96"
        };
        static constexpr std::array kDBs = {-60.f, -72.f, -96.f};
        static constexpr int kDefaultI = 0;

        static float getMinDBFromIndex(const float x) {
            return kDBs[static_cast<size_t>(std::round(x))];
        }
    };

    class PFFTPreON : public NABoolParameters<PFFTPreON> {
    public:
        static constexpr auto kID = "fft_pre_on";
        static constexpr auto kName = "";
        static constexpr auto kDefaultV = true;
    };

    class PFFTPostON : public NABoolParameters<PFFTPostON> {
    public:
        static constexpr auto kID = "fft_post_on";
        static constexpr auto kName = "";
        static constexpr auto kDefaultV = true;
    };

    class PFFTSideON : public NABoolParameters<PFFTSideON> {
    public:
        static constexpr auto kID = "fft_side_on";
        static constexpr auto kName = "";
        static constexpr auto kDefaultV = false;
    };

    class PFFTSpeed : public NAChoiceParameters<PFFTSpeed> {
    public:
        static constexpr auto kID = "fft_speed";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Very Fast", "Fast", "Medium", "Slow", "Very Slow"
        };
        static constexpr std::array kSpeeds = {4.0, 2.0, 1.0, 0.5, 0.25};
        static constexpr int kDefaultI = 2;
    };

    class PFFTTilt : public NAChoiceParameters<PFFTTilt> {
    public:
        static constexpr auto kID = "fft_tilt";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "0 dB/oct", "1.5 dB/oct", "3 dB/oct", "4.5 dB/oct", "6 dB/oct"
        };
        static constexpr std::array<float, 5> kSlopes{0.f, 1.5f, 3.f, 4.5f, 6.f};
        static constexpr int kDefaultI = 3;
    };

    class PFFTSmoothOCTValue : public NAChoiceParameters<PFFTSmoothOCTValue> {
    public:
        static constexpr auto kID = "fft_smooth_oct_value";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "1/24", "1/12", "1/6", "1/3", "1"
        };
        static constexpr std::array<double, 5> kValues{
            1. / 24., 1. / 12., 1. / 6., 1. / 3., 1.};
        static constexpr int kDefaultI = 1;
    };

    class PFFTSmoothERBValue : public NAChoiceParameters<PFFTSmoothERBValue> {
    public:
        static constexpr auto kID = "fft_smooth_erb_value";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "1/4", "1/2", "1", "2", "4"
        };
        static constexpr std::array<double, 5> kValues{
            1. / 4., 1. / 2., 1., 2., 4.};
        static constexpr int kDefaultI = 1;
    };

    class PFFTSmoothType : public NAChoiceParameters<PFFTSmoothType> {
    public:
        static constexpr auto kID = "fft_smooth_type";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "OCT", "ERB"
        };
        static constexpr int kDefaultI = 1;
    };

    class PFFTFreezeON : public NABoolParameters<PFFTFreezeON> {
    public:
        static constexpr auto kID = "fft_freeze_on";
        static constexpr auto kName = "";
        static constexpr auto kDefaultV = false;
    };

    class PFFTStereo : public NAChoiceParameters<PFFTStereo> {
    public:
        static constexpr auto kID = "fft_stereo";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Stereo", "Left", "Right", "Mid", "Side"
        };
        static constexpr int kDefaultI = 0;
    };

    class PCollisionON : public NABoolParameters<PCollisionON> {
    public:
        static constexpr auto kID = "collision_on";
        static constexpr auto kName = "";
        static constexpr auto kDefaultV = false;
    };

    class PCollisionStrength : public NAFloatParameters<PCollisionStrength> {
    public:
        static constexpr auto kID = "collision_strength";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.f, 1.f, 0.01f);
        static constexpr auto kDefaultV = .5f;
    };

    class PPianoRollON : public NABoolParameters<PPianoRollON> {
    public:
        static constexpr auto kID = "piano_roll_on";
        static constexpr auto kName = "";
        static constexpr auto kDefaultV = false;
    };

    class PValueDisplayON : public NABoolParameters<PValueDisplayON> {
    public:
        static constexpr auto kID = "value_display_on";
        static constexpr auto kName = "";
        static constexpr auto kDefaultV = false;
    };

    class PMeterDisplayON : public NABoolParameters<PMeterDisplayON> {
    public:
        static constexpr auto kID = "meter_display_on";
        static constexpr auto kName = "";
        static constexpr auto kDefaultV = false;
    };

    inline juce::AudioProcessorValueTreeState::ParameterLayout getNAParameterLayout() {
        return zljuce::makeGlobalLayout<
            PEQMaxDB, PFFTTopDB, PFFTMinDB,
            PFFTPreON, PFFTPostON, PFFTSideON,
            PFFTSmoothOCTValue, PFFTSmoothERBValue, PFFTSmoothType,
            PFFTSpeed, PFFTTilt, PFFTFreezeON, PFFTStereo,
            PCollisionON, PCollisionStrength,
            PPianoRollON, PValueDisplayON, PMeterDisplayON>();
    }

    // editor preferences
    class PWindowW : public FloatParameters<PWindowW> {
    public:
        static constexpr auto kID = "window_w";
        static constexpr auto kName = "";
        static constexpr auto kMinV = 600.f;
        static constexpr auto kMaxV = 6000.f;
        static constexpr auto kDefaultV = 600.f;
        inline static const auto kRange = juce::NormalisableRange<float>(kMinV, kMaxV, 1.f);
    };

    class PWindowH : public FloatParameters<PWindowH> {
    public:
        static constexpr auto kID = "window_h";
        static constexpr auto kName = "";
        static constexpr auto kMinV = 345.f;
        static constexpr auto kMaxV = 6000.f;
        static constexpr auto kDefaultV = 371.f;
        inline static const auto kRange = juce::NormalisableRange<float>(kMinV, kMaxV, 1.f);
    };

    class PUIStyle : public ChoiceParameters<PUIStyle> {
    public:
        static constexpr auto kID = "ui_scale";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Soft", "Flat"
        };
        static constexpr int kDefaultI = 1;
    };

    class PValueStyle : public ChoiceParameters<PValueStyle> {
    public:
        static constexpr auto kID = "value_style";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Normal", "Compact"
        };
        static constexpr int kDefaultI = 1;
    };

    class PWindowSizeFix : public ChoiceParameters<PWindowSizeFix> {
    public:
        static constexpr auto kID = "window_size_fix";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Off", "On"
        };
        static constexpr int kDefaultI = 0;
    };

    class PFontMode : public ChoiceParameters<PFontMode> {
    public:
        static constexpr auto kID = "font_mode";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Scale", "Static"
        };
        static constexpr int kDefaultI = 0;
    };

    class PFontScale : public FloatParameters<PFontScale> {
    public:
        static constexpr auto kID = "font_scale";
        static constexpr auto kName = "";
        static constexpr auto kMaxV = .9f;
        inline static const auto kRange = juce::NormalisableRange<float>(.5f, kMaxV, .01f);
        static constexpr auto kDefaultV = .9f;
    };

    class PStaticFontSize : public FloatParameters<PStaticFontSize> {
    public:
        static constexpr auto kID = "static_font_size";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(.1f, 600.f, .01f);
        static constexpr auto kDefaultV = .9f;
    };

    class PWheelSensitivity : public FloatParameters<PWheelSensitivity> {
    public:
        static constexpr auto kID = "wheel_sensitivity";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.01f, 1.f, 0.01f);
        static constexpr auto kDefaultV = 1.f;
    };

    class PWheelFineSensitivity : public FloatParameters<PWheelFineSensitivity> {
    public:
        static constexpr auto kID = "wheel_fine_sensitivity";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.01f, 1.f, 0.01f);
        static constexpr auto kDefaultV = .12f;
    };

    class PWheelShiftReverse : public ChoiceParameters<PWheelShiftReverse> {
    public:
        static constexpr auto kID = "wheel_shift_reverse";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "No Change", "Reverse"
        };
        static constexpr int kDefaultI = 0;
    };

    class PSliderSensitivity : public FloatParameters<PSliderSensitivity> {
    public:
        static constexpr auto kID = "slider_sensitivity";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.01f, 1.f, 0.01f);
        static constexpr auto kDefaultV = 1.f;
    };

    class PSliderFineSensitivity : public FloatParameters<PSliderFineSensitivity> {
    public:
        static constexpr auto kID = "slider_fine_sensitivity";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.01f, 1.f, 0.01f);
        static constexpr auto kDefaultV = .25f;
    };

    class PDraggerSensitivity : public FloatParameters<PDraggerSensitivity> {
    public:
        static constexpr auto kID = "dragger_sensitivity";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.01f, 1.f, 0.01f);
        static constexpr auto kDefaultV = 1.f;
    };

    class PDraggerFineSensitivity : public FloatParameters<PDraggerFineSensitivity> {
    public:
        static constexpr auto kID = "dragger_fine_sensitivity";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.01f, 1.f, 0.01f);
        static constexpr auto kDefaultV = .25f;
    };

    class PWheelComboboxSensitivity : public FloatParameters<PWheelComboboxSensitivity> {
    public:
        static constexpr auto kID = "wheel_combobox_sensitivity";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.01f, 1.f, 0.01f);
        static constexpr auto kDefaultV = .5f;
    };

    class PRotaryStyle : public ChoiceParameters<PRotaryStyle> {
    public:
        static constexpr auto kID = "rotary_style";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Circular", "Horizontal", "Vertical", "Horiz + Vert"
        };
        static constexpr int kDefaultI = 3;
        inline static std::array<juce::Slider::SliderStyle, 4> styles{
            juce::Slider::Rotary,
            juce::Slider::RotaryHorizontalDrag,
            juce::Slider::RotaryVerticalDrag,
            juce::Slider::RotaryHorizontalVerticalDrag
        };
    };

    class PSliderDoubleClickFunc : public ChoiceParameters<PSliderDoubleClickFunc> {
    public:
        static constexpr auto kID = "slider_double_click_func";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Return Default", "Open Editor"
        };
        static constexpr int kDefaultI = 1;
    };

    class PTargetRefreshSpeed : public ChoiceParameters<PTargetRefreshSpeed> {
    public:
        static constexpr auto kID = "target_refresh_speed_id";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "120 Hz", "90 Hz", "60 Hz", "30 Hz", "15 Hz"
        };
        static constexpr std::array<double, 5> kRates{120.0, 90.0, 60.0, 30.0, 15.0};
        static constexpr int kDefaultI = 3;
    };

    class PFFTQuality : public ChoiceParameters<PFFTQuality> {
    public:
        static constexpr auto kID = "fft_quality";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{"Normal", "High"};

        enum { kNormal, kHigh };

        static constexpr int kDefaultI = kNormal;
    };

    class PFFTExtraTilt : public FloatParameters<PFFTExtraTilt> {
    public:
        static constexpr auto kID = "fft_extra_tilt";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(-4.5f, 4.5f, .01f);
        static constexpr auto kDefaultV = 0.f;
    };

    class PFFTExtraSpeed : public FloatParameters<PFFTExtraSpeed> {
    public:
        static constexpr auto kID = "fft_extra_speed";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.f, 2.f, .01f);
        static constexpr auto kDefaultV = 1.f;
    };

    class PComboboxAlignment : public ChoiceParameters<PComboboxAlignment> {
    public:
        static constexpr auto kID = "combobox_alignment";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{"Left", "Center", "Right"};

        enum { kLeft, kCenter, kRight };

        static constexpr int kDefaultI = kCenter;
    };

    class PSingleEQCurveThickness : public FloatParameters<PSingleEQCurveThickness> {
    public:
        static constexpr auto kID = "single_eq_curve_thickness";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.f, 2.f, .01f);
        static constexpr auto kDefaultV = 1.f;
    };

    class PSumEQCurveThickness : public FloatParameters<PSumEQCurveThickness> {
    public:
        static constexpr auto kID = "sum_eq_curve_thickness";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(0.f, 2.f, .01f);
        static constexpr auto kDefaultV = 1.f;
    };

    class PTooltipLang : public ChoiceParameters<PTooltipLang> {
    public:
        static constexpr auto kID = "tool_tip_lang";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Off",
            "System",
            "English",
            juce::String(juce::CharPointer_UTF8("简体中文")),
            juce::String(juce::CharPointer_UTF8("繁體中文")),
            juce::String(juce::CharPointer_UTF8("Italiano")),
            juce::String(juce::CharPointer_UTF8("日本語")),
            juce::String(juce::CharPointer_UTF8("Deutsch")),
            juce::String(juce::CharPointer_UTF8("Español"))
        };
        static constexpr int kDefaultI = 1;
    };

    class PColourMapIdx : public ChoiceParameters<PColourMapIdx> {
    public:
        static constexpr auto kID = "colour_map_idx";
        static constexpr auto kName = "";
        inline static const auto kChoices = juce::StringArray{
            "Default Light", "Default Dark",
            "Seaborn Normal Light", "Seaborn Normal Dark",
            "Seaborn Bright Light", "Seaborn Bright Dark"
        };

        enum ColourMapName {
            kDefaultLight,
            kDefaultDark,
            kSeabornNormalLight,
            kSeabornNormalDark,
            kSeabornBrightLight,
            kSeabornBrightDark,
            kColourMapNum
        };

        static constexpr int kDefaultI = 0;
    };

    class PColourMap1Idx : public ChoiceParameters<PColourMap1Idx> {
    public:
        static constexpr auto kID = "colour_map_1_idx";
        static constexpr auto kName = "";
        inline static const auto kChoices = PColourMapIdx::kChoices;
        static constexpr int kDefaultI = 1;
    };

    class PColourMap2Idx : public ChoiceParameters<PColourMap2Idx> {
    public:
        static constexpr auto kID = "colour_map_2_idx";
        static constexpr auto kName = "";
        inline static const auto kChoices = PColourMapIdx::kChoices;
        static constexpr int kDefaultI = 5;
    };

    class PCurveDBScale0 : public FloatParameters<PCurveDBScale0> {
    public:
        static constexpr auto kID = "curve_db0";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(1.f, 30.f, 1.f);
        static constexpr auto kDefaultV = 6.f;
    };

    class PCurveDBScale1 : public FloatParameters<PCurveDBScale1> {
    public:
        static constexpr auto kID = "curve_db1";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(1.f, 30.f, 1.f);
        static constexpr auto kDefaultV = 12.f;
    };

    class PCurveDBScale2 : public FloatParameters<PCurveDBScale2> {
    public:
        static constexpr auto kID = "curve_db2";
        static constexpr auto kName = "";
        inline static const auto kRange = juce::NormalisableRange<float>(1.f, 30.f, 1.f);
        static constexpr auto kDefaultV = 30.f;
    };

    class PMouseOption {
    public:
        inline static const auto kChoices = juce::StringArray{
            "Left Click", "Right Click", "Left Double Click", "Right Double Click"
        };
    };

    class PKeyOption {
    public:
        inline static const auto kChoices = juce::StringArray{
#if JUCE_MAC
            "None", "Command", "Shift", "Option"
#else
            "None", "Ctrl", "Shift", "Alt"
#endif
        };
    };

    class PEnterSoloMouse : public ChoiceParameters<PEnterSoloMouse> {
    public:
        static constexpr auto kID = "enter_solo_mouse";
        static constexpr auto kName = "";
        inline static const auto kChoices = PMouseOption::kChoices;
        static constexpr int kDefaultI = 1;
    };

    class PEnterSoloKey : public ChoiceParameters<PEnterSoloKey> {
    public:
        static constexpr auto kID = "enter_solo_key";
        static constexpr auto kName = "";
        inline static const auto kChoices = PKeyOption::kChoices;
        static constexpr int kDefaultI = 0;
    };

    class PExitSoloMouse : public ChoiceParameters<PExitSoloMouse> {
    public:
        static constexpr auto kID = "exit_solo_mouse";
        static constexpr auto kName = "";
        inline static const auto kChoices = PMouseOption::kChoices;
        static constexpr int kDefaultI = 1;
    };

    class PExitSoloKey : public ChoiceParameters<PExitSoloKey> {
    public:
        static constexpr auto kID = "exit_solo_key";
        static constexpr auto kName = "";
        inline static const auto kChoices = PKeyOption::kChoices;
        static constexpr int kDefaultI = 0;
    };

    class PRightClickMenuMouse : public ChoiceParameters<PRightClickMenuMouse> {
    public:
        static constexpr auto kID = "right_click_menu_mouse";
        static constexpr auto kName = "";
        inline static const auto kChoices = PMouseOption::kChoices;
        static constexpr int kDefaultI = 1;
    };

    class PRightClickMenuKey : public ChoiceParameters<PRightClickMenuKey> {
    public:
        static constexpr auto kID = "right_click_menu_key";
        static constexpr auto kName = "";
        inline static const auto kChoices = PKeyOption::kChoices;
        static constexpr int kDefaultI = 3;
    };

    class PToggleDynamicMouse : public ChoiceParameters<PToggleDynamicMouse> {
    public:
        static constexpr auto kID = "toggle_dynamic_mouse";
        static constexpr auto kName = "";
        inline static const auto kChoices = PMouseOption::kChoices;
        static constexpr int kDefaultI = 2;
    };

    class PToggleDynamicKey : public ChoiceParameters<PToggleDynamicKey> {
    public:
        static constexpr auto kID = "toggle_dynamic_key";
        static constexpr auto kName = "";
        inline static const auto kChoices = PKeyOption::kChoices;
        static constexpr int kDefaultI = 1;
    };

    class PToggleBypassMouse : public ChoiceParameters<PToggleBypassMouse> {
    public:
        static constexpr auto kID = "toggle_bypass_mouse";
        static constexpr auto kName = "";
        inline static const auto kChoices = PMouseOption::kChoices;
        static constexpr int kDefaultI = 0;
    };

    class PToggleBypassKey : public ChoiceParameters<PToggleBypassKey> {
    public:
        static constexpr auto kID = "toggle_bypass_key";
        static constexpr auto kName = "";
        inline static const auto kChoices = PKeyOption::kChoices;
        static constexpr int kDefaultI = 3;
    };

    class PDeleteBandMouse : public ChoiceParameters<PDeleteBandMouse> {
    public:
        static constexpr auto kID = "delete_band_mouse";
        static constexpr auto kName = "";
        inline static const auto kChoices = PMouseOption::kChoices;
        static constexpr int kDefaultI = 3;
    };

    class PDeleteBandKey : public ChoiceParameters<PDeleteBandKey> {
    public:
        static constexpr auto kID = "delete_band_key";
        static constexpr auto kName = "";
        inline static const auto kChoices = PKeyOption::kChoices;
        static constexpr int kDefaultI = 3;
    };

    inline constexpr std::array<std::string_view, 9> kColourNames{
        "text", "background",
        "shadow", "glow",
        "grid",
        "pre", "post", "side",
        "collision"
    };

    struct ColourDefaultSetting {
        int r, g, b;
        bool has_opacity;
        float opacity;
    };

    inline constexpr std::array<ColourDefaultSetting, 9> kColourDefaults{
        ColourDefaultSetting{247, 246, 244, true, 1.f},
        ColourDefaultSetting{20, 16, 9, true, 1.f},
        ColourDefaultSetting{0, 0, 0, true, 1.f},
        ColourDefaultSetting{70, 66, 62, true, 1.f},
        ColourDefaultSetting{112, 112, 112, true, .25f},
        ColourDefaultSetting{112, 112, 112, true, .2f},
        ColourDefaultSetting{112, 112, 112, true, .2f},
        ColourDefaultSetting{252, 18, 197, true, .1f},
        ColourDefaultSetting{255, 0, 0, true, 1.f},
    };

    namespace detail {
        template <size_t Index>
        inline void addOneColour(juce::AudioProcessorValueTreeState::ParameterLayout& layout) {
            using zljuce::globalParameter;
            constexpr auto defaults = kColourDefaults[Index];
            const auto id = [](const char* suffix) {
                return juce::ParameterID(std::string(kColourNames[Index]) + suffix, kVersionHint);
            };
            static const juce::AudioParameterInt red{id("_r"), "", 0, 255, defaults.r};
            static const juce::AudioParameterInt green{id("_g"), "", 0, 255, defaults.g};
            static const juce::AudioParameterInt blue{id("_b"), "", 0, 255, defaults.b};
            layout.add(globalParameter(red), globalParameter(green), globalParameter(blue));

            if constexpr (defaults.has_opacity) {
                static const juce::AudioParameterFloat opacity{
                    id("_o"), "", juce::NormalisableRange<float>(0.f, 1.f, .01f), defaults.opacity
                };
                layout.add(globalParameter(opacity));
            }
        }
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout getStateParameterLayout() {
        auto layout = zljuce::makeGlobalLayout<
            PWindowW, PWindowH, PUIStyle, PValueStyle, PWindowSizeFix,
            PFontMode, PFontScale, PStaticFontSize,
            PWheelSensitivity, PWheelFineSensitivity, PWheelShiftReverse,
            PSliderSensitivity, PSliderFineSensitivity,
            PDraggerSensitivity, PDraggerFineSensitivity, PWheelComboboxSensitivity,
            PRotaryStyle, PSliderDoubleClickFunc, PTargetRefreshSpeed,
            PFFTQuality, PFFTExtraTilt, PFFTExtraSpeed,
            PComboboxAlignment, PSingleEQCurveThickness, PSumEQCurveThickness, PTooltipLang,
            PCurveDBScale0, PCurveDBScale1, PCurveDBScale2>();

        [&layout]<size_t... Indices>(std::index_sequence<Indices...>) {
            (detail::addOneColour<Indices>(layout), ...);
        }(std::make_index_sequence<kColourNames.size()>{});

        using zljuce::globalParameter;
        layout.add(globalParameter<PColourMap1Idx>(), globalParameter<PColourMap2Idx>(),
                   globalParameter<PEnterSoloMouse>(), globalParameter<PEnterSoloKey>(),
                   globalParameter<PExitSoloMouse>(), globalParameter<PExitSoloKey>(),
                   globalParameter<PRightClickMenuMouse>(), globalParameter<PRightClickMenuKey>(),
                   globalParameter<PToggleDynamicMouse>(), globalParameter<PToggleDynamicKey>(),
                   globalParameter<PToggleBypassMouse>(), globalParameter<PToggleBypassKey>(),
                   globalParameter<PDeleteBandMouse>(), globalParameter<PDeleteBandKey>());
        return layout;
    }
}
