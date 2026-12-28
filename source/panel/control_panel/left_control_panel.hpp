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

#include "../../PluginProcessor.hpp"
#include "../../gui/attachment/button_attachment.hpp"
#include "../../gui/attachment/combobox_attachment.hpp"
#include "../../gui/attachment/component_updater.hpp"
#include "../../gui/attachment/slider_attachment.hpp"
#include "../../gui/button/click_button/click_button.hpp"
#include "../../gui/button/click_text_button/click_text_button.hpp"
#include "../../gui/combobox/compact_combobox/compact_combobox.hpp"
#include "../../gui/label/name_look_and_feel.hpp"
#include "../../gui/slider/two_value_rotary_slider/two_value_rotary_slider.hpp"
#include "../helper/helper.hpp"
#include "../helper/freq_note.hpp"
#include "../multilingual/tooltip_helper.hpp"
#include "../background/panel_background.hpp"

namespace zlpanel {
    class LeftControlPanel final : public juce::Component {
    public:
        explicit LeftControlPanel(PluginProcessor& p, zlgui::UIState& base,
                                  const multilingual::TooltipHelper& tooltip_helper);

        ~LeftControlPanel() override;

        int getIdealWidth() const;

        void resized() override;

        void lookAndFeelChanged() override;

        void repaintCallBackSlow();

        void setMono(const bool mono) {
            combobox_helper::setMono(stereo_box_, mono_icon_, mono);
        }

        void updateBand();

        void updateFreqMax(double freq_max);

        [[nodiscard]] bool isDynamicActive() const { return dynamic_on_; }

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        zlgui::attachment::ComponentUpdater updater_;

        PanelBackground control_background_;

        zlgui::button::ClickButton close_button_;

        zlgui::button::ClickButton bypass_button_;
        std::atomic<float>* filter_status_ptr_{nullptr};

        zlgui::label::NameLookAndFeel label_laf_;

        juce::Label freq_label_;
        juce::Label gain_label_;
        juce::Label q_label_;

        zlgui::button::ClickTextButton pass_scale_button_;
        std::unique_ptr<zlgui::attachment::ButtonAttachment<true>> pass_scale_button_attachment_;

        zlgui::button::ClickButton left_button_;

        juce::Label band_label_;

        zlgui::button::ClickButton right_button_;

        zlgui::combobox::CompactCombobox ftype_box_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> ftype_attachment_;

        zlgui::combobox::CompactCombobox slope_box_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> slope_attachment_;

        zlgui::combobox::CompactCombobox stereo_box_;
        juce::DrawableComponent mono_icon_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> stereo_attachment_;

        zlgui::slider::TwoValueRotarySlider<false, false, false> q_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> q_attachment_;

        zlgui::button::ClickButton dynamic_button_;

        std::atomic<float>& max_db_idx_ref_;
        float c_max_db_idx_{-1.f};

        zlgui::slider::TwoValueRotarySlider<false, false, false> freq_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> freq_attachment_;
        double freq_max_{20000.0};

        zlgui::slider::TwoValueRotarySlider<false, true, false> gain_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> gain_attachment_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> target_gain_attachment_;

        zlgui::slider::TwoValueRotarySlider<false, false, false> pass_scale_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> pass_scale_attachment_;
        std::atomic<float>* pass_scale_on_ptr_{nullptr};

        std::atomic<float>* ftype_ptr_{nullptr};
        int c_ftype_{-1};

        std::atomic<float>* slope_ptr_{nullptr};
        int c_slope_{-1};

        std::atomic<float>* dynamic_on_ptr_{nullptr};
        bool dynamic_on_{false};

        void enableSlope(bool f);

        void enableGain(bool f);

        void showPassScale(bool f);

        void enableQ(bool f);

        void updateGainSliderDraggingDistance();

        void updateGainSliderComponentID();
    };
}
