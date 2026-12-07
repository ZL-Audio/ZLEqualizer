// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../../state/ui_state.hpp"

#include "../../gui/combobox/compact_combobox/compact_combobox.hpp"
#include "../../gui/label/name_look_and_feel.hpp"
#include "../../gui/slider/compact_linear_slider/compact_linear_slider.hpp"
#include "../../PluginProcessor.hpp"
#include "../helper/panel_constants.hpp"

namespace zlpanel {
    class OtherUISettingPanel final : public juce::Component,
                                      private juce::ComboBox::Listener {
    public:
        explicit OtherUISettingPanel(PluginProcessor& p, zlgui::UIState& base);

        void loadSetting();

        void saveSetting();

        void resetSetting();

        int getIdealHeight() const;

        void resized() override;

        void setParentWidth(int width);

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        zlgui::label::NameLookAndFeel name_laf_;

        juce::Label ui_style_label_;
        zlgui::combobox::CompactCombobox ui_style_box_;
        juce::Label value_style_label_;
        zlgui::combobox::CompactCombobox value_style_box_;
        juce::Label refresh_rate_label_;
        zlgui::combobox::CompactCombobox refresh_rate_box_;
        juce::Label fft_quality_label_;
        zlgui::combobox::CompactCombobox fft_quality_box_;
        juce::Label fft_label_;
        zlgui::slider::CompactLinearSlider<true, true, true> fft_tilt_slider_, fft_speed_slider_;
        juce::Label combobox_alignment_label_;
        zlgui::combobox::CompactCombobox combobox_alignment_box_;
        juce::Label curve_thick_label_;
        zlgui::slider::CompactLinearSlider<true, true, true> single_curve_slider_, sum_curve_slider_;
        juce::Label tooltip_label_;
        zlgui::combobox::CompactCombobox tooltip_box_;
        juce::Label font_label_;
        zlgui::combobox::CompactCombobox font_mode_box_;
        zlgui::slider::CompactLinearSlider<true, true, true> font_scale_slider_;
        zlgui::slider::CompactLinearSlider<true, true, true> static_font_size_slider_;
        juce::Label curve_db_label_;
        zlgui::slider::CompactLinearSlider<true, true, true> curve_db0_slider_;
        zlgui::slider::CompactLinearSlider<true, true, true> curve_db1_slider_;
        zlgui::slider::CompactLinearSlider<true, true, true> curve_db2_slider_;
        juce::Label window_size_fix_label_;
        zlgui::combobox::CompactCombobox window_size_fix_box_;
        int parent_width_{0};

        void comboBoxChanged(juce::ComboBox* comboBoxThatHasChanged) override;
    };
}
