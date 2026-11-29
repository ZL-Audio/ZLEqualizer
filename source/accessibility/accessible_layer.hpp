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
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "../PluginProcessor.hpp"
#include "../gui/attachment/button_attachment.hpp"
#include "../gui/attachment/combobox_attachment.hpp"
#include "../gui/attachment/component_updater.hpp"
#include "../gui/attachment/slider_attachment.hpp"
#include "../state/ui_state.hpp"
#include "accessible_band_group.hpp"
#include "accessible_widgets.hpp"

namespace zlaccessibility {
    class AccessibleLayer final : public juce::Component,
                                  private juce::ValueTree::Listener,
                                  private juce::FocusChangeListener {
    public:
        AccessibleLayer(PluginProcessor& p, zlgui::UIState& base, AccessibleOverlayHost& overlay_host);

        ~AccessibleLayer() override;

        void resized() override;

        void syncFromState();

        bool focusBoundaryControl(bool move_to_first);

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
        }

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        AccessibleOverlayHost& overlay_host_;

        NoPaintLookAndFeel no_paint_laf_;
        zlgui::attachment::ComponentUpdater updater_;

        // Landmark groups
        AccessibleGroup global_group_{"Global Controls"};
        AccessibleGroup bands_group_{"EQ Bands"};
        AccessibleGroup output_group_{"Output Controls"};
        AccessibleGroup analyzer_group_{"Analyzer and Display Controls"};

        // Global controls
        juce::ComboBox filter_structure_box_;
        juce::ToggleButton bypass_button_;
        juce::ToggleButton ext_side_button_;
        juce::ToggleButton ui_settings_button_;

        // EQ Bands controls + lazy per-active-band groups
        juce::TextButton add_band_button_;
        juce::TextButton paste_band_button_;
        std::array<std::unique_ptr<AccessibleBandGroup>, zlp::kBandNum> band_groups_;

        // Output controls
        AccessibleSlider output_gain_slider_;
        AccessibleSlider gain_scale_slider_;
        juce::ToggleButton static_gain_button_;
        juce::ToggleButton loudness_match_button_;
        juce::ToggleButton auto_gain_button_;
        juce::ToggleButton phase_flip_button_;
        juce::ComboBox output_stereo_box_;
        AccessibleSlider lookahead_slider_;

        // Analyzer & display controls
        juce::ToggleButton fft_pre_button_;
        juce::ToggleButton fft_post_button_;
        juce::ToggleButton fft_side_button_;
        juce::ComboBox fft_speed_box_;
        juce::ComboBox fft_slope_box_;
        juce::ComboBox fft_smooth_type_box_;
        juce::ComboBox fft_smooth_oct_box_;
        juce::ComboBox fft_smooth_erb_box_;
        juce::ToggleButton fft_freeze_button_;
        juce::ComboBox fft_stereo_box_;
        juce::ToggleButton collision_button_;
        AccessibleSlider collision_strength_slider_;
        juce::ToggleButton value_display_button_;
        juce::ToggleButton meter_display_button_;
        juce::ToggleButton piano_roll_button_;
        juce::ComboBox eq_max_db_box_;

        // Persistent attachments (declared after widgets for safe destruction order)
        zlgui::attachment::ComboBoxAttachment<true> filter_structure_attach_;
        zlgui::attachment::ButtonAttachment<true> bypass_attach_;
        zlgui::attachment::ButtonAttachment<true> ext_side_attach_;

        zlgui::attachment::SliderAttachment<true> output_gain_attach_;
        zlgui::attachment::SliderAttachment<true> gain_scale_attach_;
        zlgui::attachment::ButtonAttachment<true> static_gain_attach_;
        zlgui::attachment::ButtonAttachment<true> auto_gain_attach_;
        zlgui::attachment::ButtonAttachment<true> phase_flip_attach_;
        zlgui::attachment::ComboBoxAttachment<true> output_stereo_attach_;
        zlgui::attachment::SliderAttachment<true> lookahead_attach_;

        zlgui::attachment::ButtonAttachment<true> fft_pre_attach_;
        zlgui::attachment::ButtonAttachment<true> fft_post_attach_;
        zlgui::attachment::ButtonAttachment<true> fft_side_attach_;
        zlgui::attachment::ComboBoxAttachment<true> fft_speed_attach_;
        zlgui::attachment::ComboBoxAttachment<true> fft_slope_attach_;
        zlgui::attachment::ComboBoxAttachment<true> fft_smooth_type_attach_;
        zlgui::attachment::ComboBoxAttachment<true> fft_smooth_oct_attach_;
        zlgui::attachment::ComboBoxAttachment<true> fft_smooth_erb_attach_;
        zlgui::attachment::ButtonAttachment<true> fft_freeze_attach_;
        zlgui::attachment::ComboBoxAttachment<true> fft_stereo_attach_;
        zlgui::attachment::ButtonAttachment<true> collision_attach_;
        zlgui::attachment::SliderAttachment<true> collision_strength_attach_;
        zlgui::attachment::ButtonAttachment<true> value_display_attach_;
        zlgui::attachment::ButtonAttachment<true> meter_display_attach_;
        zlgui::attachment::ButtonAttachment<true> piano_roll_attach_;
        zlgui::attachment::ComboBoxAttachment<true> eq_max_db_attach_;

        double current_sample_rate_{0.0};
        double freq_max_{20000.0};
        bool syncing_{false};

        void syncActiveBandGroups();

        void addNewBand();

        void deleteBand(size_t band);

        void splitBand(size_t band1, zlp::FilterStereo stereo1, zlp::FilterStereo stereo2);

        void copyBand(size_t band) const;

        void pasteBand();

        void syncSmoothBoxVisibility();

        void syncLoudnessMatchToggle();

        void syncUISettingsToggle();

        void updateFocusBanner(juce::Component* focused);

        [[nodiscard]] float getCurrentMaxDB() const;

        void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& property) override;

        void globalFocusChanged(juce::Component* focused_component) override;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AccessibleLayer)
    };
}
