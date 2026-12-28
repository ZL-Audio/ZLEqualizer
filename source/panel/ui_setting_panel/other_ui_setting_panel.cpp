// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "other_ui_setting_panel.hpp"

namespace zlpanel {
    OtherUISettingPanel::OtherUISettingPanel(PluginProcessor& p, zlgui::UIState& base) :
        p_ref_(p),
        base_(base), name_laf_(base.gui),
        ui_style_box_(zlstate::PUIStyle::kChoices, base.gui),
        value_style_box_(zlstate::PValueStyle::kChoices, base.gui),
        refresh_rate_box_(zlstate::PTargetRefreshSpeed::kChoices, base.gui),
        fft_quality_box_(zlstate::PFFTQuality::kChoices, base.gui),
        fft_tilt_slider_("Tilt", base.gui),
        fft_speed_slider_("Speed", base.gui),
        combobox_alignment_box_(zlstate::PComboboxAlignment::kChoices, base.gui),
        single_curve_slider_("Single", base.gui),
        sum_curve_slider_("Sum", base.gui),
        tooltip_box_(zlstate::PTooltipLang::kChoices, base.gui),
        font_mode_box_(zlstate::PFontMode::kChoices, base.gui),
        font_scale_slider_("Scale", base.gui),
        static_font_size_slider_("Static", base.gui),
        curve_db0_slider_("Min", base.gui),
        curve_db1_slider_("Default", base.gui),
        curve_db2_slider_("Max", base.gui),
        window_size_fix_box_(zlstate::PWindowSizeFix::kChoices, base.gui) {
        juce::ignoreUnused(p_ref_);
        name_laf_.setFontScale(zlgui::kFontHuge);

        ui_style_label_.setText("UI Style", juce::dontSendNotification);
        ui_style_label_.setJustificationType(juce::Justification::centredRight);
        ui_style_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(ui_style_label_);
        addAndMakeVisible(ui_style_box_);

        value_style_label_.setText("Value Style", juce::dontSendNotification);
        value_style_label_.setJustificationType(juce::Justification::centredRight);
        value_style_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(value_style_label_);
        addAndMakeVisible(value_style_box_);

        refresh_rate_label_.setText("Refresh Rate", juce::dontSendNotification);
        refresh_rate_label_.setJustificationType(juce::Justification::centredRight);
        refresh_rate_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(refresh_rate_label_);
        addAndMakeVisible(refresh_rate_box_);

        fft_quality_label_.setText("FFT Quality", juce::dontSendNotification);
        fft_quality_label_.setJustificationType(juce::Justification::centredRight);
        fft_quality_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(fft_quality_label_);
        addAndMakeVisible(fft_quality_box_);

        fft_label_.setText("FFT", juce::dontSendNotification);
        fft_label_.setJustificationType(juce::Justification::centredRight);
        fft_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(fft_label_);
        fft_tilt_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(-4.5, 4.5, .01));
        fft_tilt_slider_.getSlider().setDoubleClickReturnValue(true, 0.);
        addAndMakeVisible(fft_tilt_slider_);
        fft_speed_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(0., 2., .01));
        fft_speed_slider_.getSlider().setDoubleClickReturnValue(true, 1.0);
        addAndMakeVisible(fft_speed_slider_);

        combobox_alignment_label_.setText("Combobox Alignment", juce::dontSendNotification);
        combobox_alignment_label_.setJustificationType(juce::Justification::centredRight);
        combobox_alignment_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(combobox_alignment_label_);
        addAndMakeVisible(combobox_alignment_box_);

        curve_thick_label_.setText("Curve Thickness", juce::dontSendNotification);
        curve_thick_label_.setJustificationType(juce::Justification::centredRight);
        curve_thick_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(curve_thick_label_);
        single_curve_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(0., 2., .01));
        single_curve_slider_.getSlider().setDoubleClickReturnValue(true, 1.0);
        addAndMakeVisible(single_curve_slider_);
        sum_curve_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(0., 2., .01));
        sum_curve_slider_.getSlider().setDoubleClickReturnValue(true, 1.0);
        addAndMakeVisible(sum_curve_slider_);

        tooltip_label_.setText("Tooltip", juce::dontSendNotification);
        tooltip_label_.setJustificationType(juce::Justification::centredRight);
        tooltip_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(tooltip_label_);
        addAndMakeVisible(tooltip_box_);

        font_label_.setText("UI Scaling", juce::dontSendNotification);
        font_label_.setJustificationType(juce::Justification::centredRight);
        font_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(font_label_);
        font_mode_box_.getBox().addListener(this);
        addAndMakeVisible(font_mode_box_);
        font_scale_slider_.getSlider().setNormalisableRange(
            juce::NormalisableRange<double>(.5, zlstate::PFontScale::kMaxV, .01));
        font_scale_slider_.getSlider().setDoubleClickReturnValue(true, zlstate::PFontScale::kDefaultV);
        addAndMakeVisible(font_scale_slider_);
        static_font_size_slider_.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(static_font_size_slider_);

        curve_db_label_.setText("Curve DB Scale", juce::dontSendNotification);
        curve_db_label_.setJustificationType(juce::Justification::centredRight);
        curve_db_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(curve_db_label_);
        curve_db0_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(1., 30.0, 1.));
        curve_db0_slider_.getSlider().setDoubleClickReturnValue(true, 6.0);
        addAndMakeVisible(curve_db0_slider_);
        curve_db1_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(1., 30.0, 1.));
        curve_db1_slider_.getSlider().setDoubleClickReturnValue(true, 12.0);
        addAndMakeVisible(curve_db1_slider_);
        curve_db2_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(1., 30.0, 1.));
        curve_db2_slider_.getSlider().setDoubleClickReturnValue(true, 30.0);
        addAndMakeVisible(curve_db2_slider_);

        window_size_fix_label_.setText("Window Size Fix", juce::dontSendNotification);
        window_size_fix_label_.setJustificationType(juce::Justification::centredRight);
        window_size_fix_label_.setLookAndFeel(&name_laf_);
        addAndMakeVisible(window_size_fix_label_);
        addAndMakeVisible(window_size_fix_box_);
    }

    void OtherUISettingPanel::loadSetting() {
        ui_style_box_.getBox().setSelectedItemIndex(static_cast<int>(base_.gui.getUIStyle()));
        value_style_box_.getBox().setSelectedItemIndex(static_cast<int>(base_.gui.getValueStyle()));
        refresh_rate_box_.getBox().setSelectedItemIndex(static_cast<int>(base_.getRefreshRateID()));
        fft_quality_box_.getBox().setSelectedItemIndex(static_cast<int>(base_.getFFTQuality()));
        fft_tilt_slider_.getSlider().setValue(static_cast<double>(base_.getFFTExtraTilt()));
        fft_speed_slider_.getSlider().setValue(static_cast<double>(base_.getFFTExtraSpeed()));
        combobox_alignment_box_.getBox().setSelectedItemIndex(static_cast<int>(base_.gui.getComboboxAlignment()));
        single_curve_slider_.getSlider().setValue(base_.getSingleEQCurveThickness());
        sum_curve_slider_.getSlider().setValue(base_.getSumEQCurveThickness());
        tooltip_box_.getBox().setSelectedItemIndex(static_cast<int>(base_.gui.getTooltipLangID()));
        font_mode_box_.getBox().setSelectedItemIndex(static_cast<int>(base_.gui.getFontMode()), juce::sendNotificationSync);
        font_scale_slider_.getSlider().setValue(static_cast<double>(base_.gui.getFontScale()));
        static_font_size_slider_.getSlider().setValue(static_cast<double>(base_.gui.getFontSize()));
        curve_db0_slider_.getSlider().setValue(base_.getCurveDBScale(0));
        curve_db1_slider_.getSlider().setValue(base_.getCurveDBScale(1));
        curve_db2_slider_.getSlider().setValue(base_.getCurveDBScale(2));
        window_size_fix_box_.getBox().setSelectedItemIndex(static_cast<int>(base_.getWindowSizeFix()));
        comboBoxChanged(&font_mode_box_.getBox());
    }

    void OtherUISettingPanel::saveSetting() {
        base_.gui.setUIStyle(static_cast<zlgui::UIStyle>(ui_style_box_.getBox().getSelectedItemIndex()));
        base_.gui.setValueStyle(static_cast<zlgui::ValueStyle>(value_style_box_.getBox().getSelectedItemIndex()));
        base_.setRefreshRateID(static_cast<size_t>(refresh_rate_box_.getBox().getSelectedItemIndex()));
        base_.setFFTQuality(static_cast<size_t>(fft_quality_box_.getBox().getSelectedItemIndex()));
        base_.setFFTExtraTilt(static_cast<float>(fft_tilt_slider_.getSlider().getValue()));
        base_.setFFTExtraSpeed(static_cast<float>(fft_speed_slider_.getSlider().getValue()));
        base_.gui.setComboboxAlignment(static_cast<size_t>(combobox_alignment_box_.getBox().getSelectedItemIndex()));
        base_.setSingleEQCurveThickness(static_cast<float>(single_curve_slider_.getSlider().getValue()));
        base_.setSumEQCurveThickness(static_cast<float>(sum_curve_slider_.getSlider().getValue()));
        base_.gui.setTooltipLandID(static_cast<size_t>(tooltip_box_.getBox().getSelectedItemIndex()));
        base_.gui.setFontMode(static_cast<size_t>(font_mode_box_.getBox().getSelectedItemIndex()));
        base_.gui.setFontScale(static_cast<float>(font_scale_slider_.getSlider().getValue()));
        base_.gui.setStaticFontSize(static_cast<float>(static_font_size_slider_.getSlider().getValue()));
        base_.setCurveDBScales({static_cast<float>(curve_db0_slider_.getSlider().getValue()),
                                static_cast<float>(curve_db1_slider_.getSlider().getValue()),
                                static_cast<float>(curve_db2_slider_.getSlider().getValue())});
        base_.setWindowSizeFix(window_size_fix_box_.getBox().getSelectedItemIndex() > 0);
        base_.saveToAPVTS();
    }

    void OtherUISettingPanel::resetSetting() {
        base_.gui.setUIStyle(static_cast<zlgui::UIStyle>(zlstate::PUIStyle::kDefaultI));
        base_.gui.setValueStyle(static_cast<zlgui::ValueStyle>(zlstate::PValueStyle::kDefaultI));
        base_.setRefreshRateID(zlstate::PTargetRefreshSpeed::kDefaultI);
        base_.setFFTQuality(zlstate::PFFTQuality::kDefaultI);
        base_.setFFTExtraTilt(zlstate::PFFTExtraTilt::kDefaultV);
        base_.setFFTExtraSpeed(zlstate::PFFTExtraSpeed::kDefaultV);
        base_.gui.setComboboxAlignment(zlstate::PComboboxAlignment::kDefaultI);
        base_.setSingleEQCurveThickness(zlstate::PSingleEQCurveThickness::kDefaultV);
        base_.setSumEQCurveThickness(zlstate::PSumEQCurveThickness::kDefaultV);
        base_.gui.setTooltipLandID(zlstate::PTooltipLang::kDefaultI);
        base_.gui.setFontMode(zlstate::PFontMode::kDefaultI);
        base_.gui.setFontScale(zlstate::PFontScale::kDefaultV);
        // the slider range may exclude the default font size
        base_.gui.setStaticFontSize(zlstate::PStaticFontSize::kDefaultV);
        base_.setCurveDBScales({zlstate::PCurveDBScale0::kDefaultV,
                                zlstate::PCurveDBScale1::kDefaultV,
                                zlstate::PCurveDBScale2::kDefaultV});
        base_.setWindowSizeFix(zlstate::PWindowSizeFix::kDefaultI != 0);
        base_.saveToAPVTS();
        loadSetting();
    }

    int OtherUISettingPanel::getIdealHeight() const {
        const auto padding = juce::roundToInt(base_.gui.getFontSize() * kPaddingScale * 3.f);
        const auto slider_height = juce::roundToInt(base_.gui.getFontSize() * kSliderHeightScale);

        return 12 * padding + 11 * slider_height;
    }

    void OtherUISettingPanel::resized() {
        const auto padding = juce::roundToInt(base_.gui.getFontSize() * kPaddingScale * 3.f);
        const auto slider_width = juce::roundToInt(base_.gui.getFontSize() * kSliderWidthScale);
        const auto slider_height = juce::roundToInt(base_.gui.getFontSize() * kSliderHeightScale);

        auto bound = getLocalBounds();
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            ui_style_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            ui_style_box_.setBounds(local_bound.removeFromLeft(slider_width).reduced(0, padding / 3));
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            value_style_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            value_style_box_.setBounds(local_bound.removeFromLeft(slider_width).reduced(0, padding / 3));
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            refresh_rate_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            refresh_rate_box_.setBounds(local_bound.removeFromLeft(slider_width).reduced(0, padding / 3));
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            fft_quality_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            fft_quality_box_.setBounds(local_bound.removeFromLeft(slider_width).reduced(0, padding / 3));
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            fft_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            fft_tilt_slider_.setBounds(local_bound.removeFromLeft(slider_width));
            local_bound.removeFromLeft(padding);
            fft_speed_slider_.setBounds(local_bound.removeFromLeft(slider_width));
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            combobox_alignment_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            combobox_alignment_box_.setBounds(local_bound.removeFromLeft(slider_width).reduced(0, padding / 3));
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            curve_thick_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            single_curve_slider_.setBounds(local_bound.removeFromLeft(slider_width));
            local_bound.removeFromLeft(padding);
            sum_curve_slider_.setBounds(local_bound.removeFromLeft(slider_width));
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            tooltip_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            tooltip_box_.setBounds(local_bound.removeFromLeft(slider_width).reduced(0, padding / 3));
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            font_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            font_mode_box_.setBounds(local_bound.removeFromLeft(slider_width).reduced(0, padding / 3));
            local_bound.removeFromLeft(padding);
            font_scale_slider_.setBounds(local_bound.removeFromLeft(slider_width));
            local_bound.removeFromLeft(padding);
            static_font_size_slider_.setBounds(local_bound.removeFromLeft(slider_width));

            if (parent_width_ < 2) {
                static_font_size_slider_.setVisible(false);
                return;
            }
            static_font_size_slider_.setVisible(true);
            const auto base_font_size = static_cast<float>(parent_width_) * kFontSizeOverWidth;
            const auto minimum = std::ceil(base_font_size * .25f * 100.f) / 100.;
            const auto maximum = std::floor(base_font_size * zlstate::PFontScale::kMaxV * 100.f) / 100.;
            if (maximum > minimum) {
                auto& slider = static_font_size_slider_.getSlider();
                slider.setNormalisableRange(juce::NormalisableRange<double>(minimum, maximum, .01));
                slider.setDoubleClickReturnValue(true, .5 * (minimum + maximum));
                static_font_size_slider_.visibilityChanged();
            }
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            curve_db_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            curve_db0_slider_.setBounds(local_bound.removeFromLeft(slider_width));
            local_bound.removeFromLeft(padding);
            curve_db1_slider_.setBounds(local_bound.removeFromLeft(slider_width));
            local_bound.removeFromLeft(padding);
            curve_db2_slider_.setBounds(local_bound.removeFromLeft(slider_width));
        }
        {
            bound.removeFromTop(padding);
            auto local_bound = bound.removeFromTop(slider_height);
            window_size_fix_label_.setBounds(local_bound.removeFromLeft(slider_width * 2));
            local_bound.removeFromLeft(padding);
            window_size_fix_box_.setBounds(local_bound.removeFromLeft(slider_width).reduced(0, padding / 3));
        }
    }

    void OtherUISettingPanel::setParentWidth(const int width) {
        parent_width_ = width;
    }

    void OtherUISettingPanel::comboBoxChanged(juce::ComboBox*) {
        if (font_mode_box_.getBox().getSelectedItemIndex() == 0) {
            font_scale_slider_.setInterceptsMouseClicks(true, true);
            font_scale_slider_.setAlpha(1.f);
            static_font_size_slider_.setInterceptsMouseClicks(false, false);
            static_font_size_slider_.setAlpha(.5f);
        } else {
            font_scale_slider_.setInterceptsMouseClicks(false, false);
            font_scale_slider_.setAlpha(.5f);
            static_font_size_slider_.setInterceptsMouseClicks(true, true);
            static_font_size_slider_.setAlpha(1.f);
        }
    }
}
