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
#include "accessible_match_group.hpp"
#include "accessible_slider.hpp"
#include "accessible_widgets.hpp"

namespace zlaccessibility {
    /**
     * suppress painting of the keyboard controls over the main panel
     */
    class NoPaintLookAndFeel final : public juce::LookAndFeel_V4 {
    public:
        NoPaintLookAndFeel() {
            setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
            setColour(juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        }

        void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {
        }

        void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float,
                              juce::Slider::SliderStyle, juce::Slider&) override {
        }

        void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override {
        }

        void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override {
        }

        void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override {
        }

        void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override {
        }

        void drawLabel(juce::Graphics&, juce::Label&) override {
        }

        void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool,
                           bool) override {
        }
    };

    /**
     * expose the editor controls to the keyboard and screen readers
     * while the main panel handles painting and mouse input
     */
    class AccessibleLayer final : public AccessibleGroup,
                                  private juce::ValueTree::Listener,
                                  private juce::FocusChangeListener {
    public:
        /**
         * connect the control groups to the editor and processor
         * @param p the processor that owns the parameters
         * @param base the editor state shared with the main panel
         * @param overlay_host the sibling component for focus feedback and text entry
         * @param match_panel the editor's EQ Match controls and actions
         */
        AccessibleLayer(PluginProcessor& p, zlgui::UIState& base, AccessibleOverlayHost& overlay_host,
                        zlpanel::MatchControlPanel& match_panel);

        ~AccessibleLayer() override;

        /**
         * refresh control values, band groups and the focus banner on the message thread
         */
        void syncFromState();

        /**
         * enter the layer from the editor or host with Tab or Shift+Tab
         * @param move_to_first true for the first control, false for the last
         * @return true if the layer requested keyboard focus for that control
         */
        bool focusBoundaryControl(bool move_to_first);

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        AccessibleOverlayHost& overlay_host_;

        NoPaintLookAndFeel no_paint_laf_;
        zlgui::attachment::ComponentUpdater updater_;

        AccessibleGroup global_group_{"Global Controls"};
        AccessibleGroup bands_group_{"EQ Bands"};
        AccessibleMatchGroup match_group_;
        AccessibleGroup output_group_{"Output Controls"};
        AccessibleGroup analyzer_group_{"Analyzer and Display Controls"};

        AccessibleComboBox filter_structure_box_;
        AccessibleToggleButton bypass_button_;
        AccessibleToggleButton ext_side_button_;
        AccessibleToggleButton match_button_;

        juce::TextButton add_band_button_;
        juce::TextButton paste_band_button_;
        std::array<std::unique_ptr<AccessibleBandGroup>, zlp::kBandNum> band_groups_;

        AccessibleSlider output_gain_slider_;
        AccessibleSlider gain_scale_slider_;
        AccessibleToggleButton static_gain_button_;
        AccessibleToggleButton loudness_match_button_;
        AccessibleToggleButton auto_gain_button_;
        AccessibleToggleButton phase_flip_button_;
        AccessibleComboBox output_stereo_box_;
        AccessibleSlider lookahead_slider_;

        AccessibleToggleButton fft_pre_button_;
        AccessibleToggleButton fft_post_button_;
        AccessibleToggleButton fft_side_button_;
        AccessibleComboBox fft_speed_box_;
        AccessibleComboBox fft_slope_box_;
        AccessibleComboBox fft_smooth_type_box_;
        AccessibleComboBox fft_smooth_oct_box_;
        AccessibleComboBox fft_smooth_erb_box_;
        AccessibleToggleButton fft_freeze_button_;
        AccessibleComboBox fft_stereo_box_;
        AccessibleToggleButton collision_button_;
        AccessibleSlider collision_strength_slider_;
        AccessibleToggleButton value_display_button_;
        AccessibleToggleButton meter_display_button_;
        AccessibleToggleButton piano_roll_button_;
        AccessibleComboBox eq_max_db_box_;

        // destroy attachments before their controls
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

        /**
         * switch between band editing and EQ Match without leaving focus in a hidden group
         */
        void syncMatchVisibility();

        /**
         * keep groups for enabled and bypassed bands in slot order
         * and redirect focus if the focused group disappears
         */
        void syncActiveBandGroups();

        /**
         * create a peak filter in a free slot using the selected band's channel mode when available
         */
        void addNewBand();

        /**
         * remove one band and select a neighboring band by frequency if available
         * @param band the zero-based slot to free
         */
        void deleteBand(size_t band);

        /**
         * split a band into a stereo pair and select the new band
         * @param band1 the source band index
         * @param stereo1 the channel assignment for the source band
         * @param stereo2 the channel assignment for the new band
         */
        void splitBand(size_t band1, zlp::FilterStereo stereo1, zlp::FilterStereo stereo2);

        /**
         * write a single band to the clipboard in the graph's XML format
         * @param band the zero-based slot to copy
         */
        void copyBand(size_t band);

        /**
         * fill free slots from the clipboard and select the last band pasted
         */
        void pasteBand();

        /**
         * expose only the smoothing amount for the selected analyzer mode
         */
        void syncSmoothBoxVisibility();

        /**
         * mirror the running loudness match without triggering its action
         */
        void syncLoudnessMatchToggle();

        /**
         * display the focused control and its current value
         * @param focused the keyboard focus owner, or nullptr to clear the banner
         */
        void updateFocusBanner(juce::Component* focused);

        /**
         * @return the current graph scale in dB for band operations
         */
        [[nodiscard]] float getCurrentMaxDB() const;

        /**
         * refresh solo controls when the shared solo selection changes
         */
        void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;

        void globalFocusChanged(juce::Component* focused_component) override;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AccessibleLayer)
    };
}
