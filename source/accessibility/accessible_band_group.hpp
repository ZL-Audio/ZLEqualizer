// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include <juce_gui_basics/juce_gui_basics.h>

#include "../PluginProcessor.hpp"
#include "../gui/attachment/button_attachment.hpp"
#include "../gui/attachment/combobox_attachment.hpp"
#include "../gui/attachment/component_updater.hpp"
#include "../gui/attachment/slider_attachment.hpp"
#include "../state/ui_state.hpp"
#include "accessible_slider.hpp"
#include "accessible_widgets.hpp"

namespace zlaccessibility {
    /**
     * group one band's filter controls, dynamic EQ controls and actions
     * under a title that summarizes the current band settings
     */
    class AccessibleBandGroup final : public juce::Component {
    public:
        /**
         * callbacks for band operations and accessibility tree changes handled by the layer
         */
        struct Actions {
            std::function<void(size_t)> on_delete_band;
            std::function<void(size_t, zlp::FilterStereo, zlp::FilterStereo)> on_split_band;
            std::function<void(size_t)> on_copy_band;
            std::function<void()> on_structure_changed;
        };

        /**
         * bind the controls to a fixed band slot
         * @param p the processor that owns the band parameters
         * @param base the shared selection and solo state
         * @param band_index the zero-based slot used in parameter IDs
         * @param freq_max the upper frequency limit in Hz
         * @param overlay_host the shared text editor host, or nullptr for inline editing
         * @param actions the callbacks supplied by the owning layer
         */
        AccessibleBandGroup(PluginProcessor& p,
                            zlgui::UIState& base,
                            size_t band_index,
                            double freq_max,
                            AccessibleOverlayHost* overlay_host,
                            Actions actions);

        ~AccessibleBandGroup() override = default;

        void resized() override;

        void focusOfChildComponentChanged(FocusChangeType) override;

        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override {
            return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::group);
        }

        /**
         * refresh the controls and notify screen readers when the group title changes
         */
        void syncFromState();

        /**
         * rebuild the main and sidechain frequency attachments after a sample rate change
         * @param freq_max the new upper frequency limit in Hz
         */
        void updateFreqMax(double freq_max);

        /**
         * reflect the shared solo selection without triggering either toggle's click handler
         */
        void syncSoloToggles();

        /**
         * @return the zero-based band slot, independent of the visible group order
         */
        [[nodiscard]] size_t getBandIndex() const noexcept { return band_index_; }

        /**
         * @return the group title built from the current parameters, routing and solo state
         */
        [[nodiscard]] juce::String buildBandSummary() const;

        /**
         * @return the filter type control used to focus a newly added or selected band
         */
        juce::Component& getPrimaryFocusControl() { return type_box_; }

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        const size_t band_index_;
        const std::string band_suffix_;
        Actions actions_;

        zlgui::attachment::ComponentUpdater updater_;

        // band controls
        AccessibleToggleButton active_button_;
        AccessibleToggleButton solo_button_;
        juce::ComboBox type_box_;
        juce::ComboBox slope_box_;
        juce::ComboBox stereo_box_;
        AccessibleSlider freq_slider_;
        AccessibleSlider gain_slider_;
        AccessibleToggleButton pass_scale_on_button_;
        AccessibleSlider pass_scale_slider_;
        AccessibleSlider q_slider_;
        AccessibleToggleButton dynamic_button_;

        // dynamic controls
        AccessibleGroup dynamic_group_{"Dynamic EQ Controls"};
        AccessibleSlider target_gain_slider_;
        AccessibleToggleButton dyn_bypass_button_;
        juce::ComboBox reference_box_;
        juce::ComboBox mode_box_;
        juce::ComboBox side_stereo_box_;
        AccessibleToggleButton side_link_button_;
        AccessibleToggleButton side_solo_button_;
        AccessibleSlider threshold_slider_;
        AccessibleSlider relative_threshold_slider_;
        AccessibleSlider offset_slider_;
        AccessibleSlider knee_slider_;
        AccessibleSlider knee_scale_slider_;
        AccessibleSlider attack_slider_;
        AccessibleSlider release_slider_;
        juce::ComboBox side_type_box_;
        juce::ComboBox side_slope_box_;
        AccessibleSlider side_freq_slider_;
        AccessibleSlider side_q_slider_;
        AccessibleSlider rms_length_slider_;
        AccessibleSlider rms_mix_slider_;
        AccessibleSlider dyn_smooth_slider_;

        // band actions
        juce::TextButton invert_gain_button_;
        juce::TextButton split_lr_button_;
        juce::TextButton split_ms_button_;
        juce::TextButton copy_button_;
        juce::TextButton delete_button_;

        // destroy attachments before their controls
        zlgui::attachment::ComboBoxAttachment<true> type_attach_;
        zlgui::attachment::ComboBoxAttachment<true> slope_attach_;
        zlgui::attachment::ComboBoxAttachment<true> stereo_attach_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> freq_attach_;
        zlgui::attachment::SliderAttachment<true> gain_attach_;
        zlgui::attachment::SliderAttachment<true> target_gain_attach_;
        zlgui::attachment::ButtonAttachment<true> pass_scale_on_attach_;
        zlgui::attachment::SliderAttachment<true> pass_scale_attach_;
        zlgui::attachment::SliderAttachment<true> q_attach_;

        zlgui::attachment::ButtonAttachment<true> dyn_bypass_attach_;
        zlgui::attachment::ComboBoxAttachment<true> reference_attach_;
        zlgui::attachment::ComboBoxAttachment<true> mode_attach_;
        zlgui::attachment::ComboBoxAttachment<true> side_stereo_attach_;
        zlgui::attachment::ButtonAttachment<true> side_link_attach_;
        zlgui::attachment::SliderAttachment<true> threshold_attach_;
        zlgui::attachment::SliderAttachment<true> relative_threshold_attach_;
        zlgui::attachment::SliderAttachment<true> offset_attach_;
        zlgui::attachment::SliderAttachment<true> knee_attach_;
        zlgui::attachment::SliderAttachment<true> knee_scale_attach_;
        zlgui::attachment::SliderAttachment<true> attack_attach_;
        zlgui::attachment::SliderAttachment<true> release_attach_;
        zlgui::attachment::ComboBoxAttachment<true> side_type_attach_;
        zlgui::attachment::ComboBoxAttachment<true> side_slope_attach_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> side_freq_attach_;
        zlgui::attachment::SliderAttachment<true> side_q_attach_;
        zlgui::attachment::SliderAttachment<true> rms_length_attach_;
        zlgui::attachment::SliderAttachment<true> rms_mix_attach_;
        zlgui::attachment::SliderAttachment<true> dyn_smooth_attach_;

        std::atomic<float>& filter_status_ref_;
        std::atomic<float>& ftype_ref_;
        std::atomic<float>& slope_ref_;
        std::atomic<float>& pass_scale_on_ref_;
        std::atomic<float>& dynamic_on_ref_;
        std::atomic<float>& side_ftype_ref_;
        std::atomic<float>& side_slope_ref_;

        int cached_ftype_{-1};
        int cached_slope_{-1};
        int cached_side_ftype_{-1};
        bool syncing_{false};

        /**
         * update the group title and notify screen readers only when the summary changes
         */
        void syncBandSummary();

        /**
         * adjust control availability for the filter type, channel layout and threshold mode
         */
        void syncEnableStates();

        void unlinkSidechain();

        [[nodiscard]] float getCurrentMaxDB() const;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AccessibleBandGroup)
    };
}
