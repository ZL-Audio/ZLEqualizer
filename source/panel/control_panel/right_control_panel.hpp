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
#include "../../gui/combobox/compact_combobox/compact_combobox.hpp"
#include "../../gui/label/name_look_and_feel.hpp"
#include "../../gui/slider/compact_linear_slider/compact_linear_slider.hpp"
#include "../../gui/slider/two_value_rotary_slider/two_value_rotary_slider.hpp"
#include "../helper/freq_note.hpp"
#include "../helper/helper.hpp"
#include "../multilingual/tooltip_helper.hpp"
#include "../background/panel_background.hpp"

namespace zlpanel {
    class RightControlPanel final : public juce::Component,
                                    private juce::ValueTree::Listener {
    public:
        explicit RightControlPanel(PluginProcessor& p, zlgui::UIState& base,
                                   const multilingual::TooltipHelper& tooltip_helper);

        ~RightControlPanel() override;

        int getIdealWidth() const;

        void resized() override;

        void lookAndFeelChanged() override;

        void repaintCallBackSlow();

        void setMono(const bool mono) {
            combobox_helper::setMono(side_lr_box_, mono_icon_, mono);
        }

        void updateBand();

        void updateFreqMax(double freq_max);

        const juce::Component& getAbsoluteThresholdSlider() const { return absolute_th_slider_; }

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        zlgui::attachment::ComponentUpdater updater_;

        PanelBackground control_background_;

        zlgui::button::ClickButton bypass_button_;
        std::unique_ptr<zlgui::attachment::ButtonAttachment<true>> bypass_attachment_;

        zlgui::combobox::CompactCombobox reference_box_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> reference_attachment_;

        zlgui::combobox::CompactCombobox mode_box_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> mode_attachment_;

        zlgui::button::ClickButton extra_button_;

        zlgui::combobox::CompactCombobox side_lr_box_;
        juce::DrawableComponent mono_icon_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> side_lr_attachment_;

        zlgui::button::ClickButton link_button_;
        std::unique_ptr<zlgui::attachment::ButtonAttachment<true>> link_attachment_;

        zlgui::combobox::CompactCombobox ftype_box_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> ftype_attachment_;

        zlgui::combobox::CompactCombobox slope_box_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> slope_attachment_;

        zlgui::slider::CompactLinearSlider<true, true, true> absolute_th_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> absolute_th_attachment_;

        zlgui::slider::CompactLinearSlider<true, true, true> relative_th_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> relative_th_attachment_;

        zlgui::slider::CompactLinearSlider<true, true, true> offset_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> offset_attachment_;

        zlgui::slider::CompactLinearSlider<true, true, true> knee_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> knee_attachment_;

        zlgui::slider::CompactLinearSlider<true, true, true> knee_scale_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> knee_scale_attachment_;

        zlgui::slider::CompactLinearSlider<true, true, true> attack_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> attack_attachment_;

        zlgui::slider::CompactLinearSlider<true, true, true> release_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> release_attachment_;

        zlgui::label::NameLookAndFeel label_laf_;

        juce::Label freq_label_;
        juce::Label q_label_;

        zlgui::slider::TwoValueRotarySlider<false, false, false> freq_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> freq_attachment_;
        double freq_max_{20000.0};

        zlgui::slider::TwoValueRotarySlider<false, false, false> q_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> q_attachment_;

        std::atomic<float>* ftype_ptr_{nullptr};
        std::atomic<float>* slope_ptr_{nullptr};
        int c_side_ftype_{-1};

        void updateThresholdControls();

        void mouseDown(const juce::MouseEvent& event) override;

        void mouseDrag(const juce::MouseEvent& event) override;

        void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;

        void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property) override;

        void changeBackgroundBound();
    };
}
