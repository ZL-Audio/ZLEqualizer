// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../../../../state/ui_state.hpp"

#include "../../../../PluginProcessor.hpp"
#include "../../../../gui/attachment/combobox_attachment.hpp"
#include "../../../../gui/attachment/component_updater.hpp"
#include "../../../../gui/attachment/slider_attachment.hpp"
#include "../../../../gui/button/click_button/click_button.hpp"
#include "../../../../gui/combobox/compact_combobox/compact_combobox.hpp"
#include "../../../../gui/slider/compact_linear_slider/compact_linear_slider.hpp"
#include "../../../helper/helper.hpp"
#include "../../../helper/freq_note.hpp"
#include "../../../multilingual/tooltip_helper.hpp"
#include "../../../background/panel_background.hpp"

namespace zlpanel {
    class FloatPopPanel final : public juce::Component,
                                private juce::ValueTree::Listener {
    public:
        explicit FloatPopPanel(PluginProcessor& p, zlgui::UIState& base,
                               const multilingual::TooltipHelper& tooltip_helper);

        ~FloatPopPanel() override;

        void resized() override;

        void repaintCallBackSlow();

        void setMono(const bool mono) {
            combobox_helper::setMono(lr_box_, mono_icon_, mono);
        }

        void updateBand();

        int getIdealHeight() const;

        int getIdealWidth() const;

        void updatePosition(juce::Point<float> position,
                            juce::Point<float> target_position);

        void setTargetVisible(bool is_target_visible);

        void updateFloatingBound(juce::Rectangle<float> bound);

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        zlgui::attachment::ComponentUpdater updater_{};

        PanelBackground control_background_;

        bool is_target_visible_{false};
        juce::Point<float> position_{};
        juce::Point<float> target_position_{};
        juce::Point<float> upper_center_{};
        juce::Point<float> lower_center_{};
        juce::Point<float> left_center_{};
        juce::Point<float> right_center_{};
        float ideal_height_{}, ideal_width_{};

        float x_min_{}, x_max_{}, x_mid_{}, y_min_{}, y_max_{};
        float floating_top_{}, floating_bottom_{};
        float y1_{}, y2_{}, y3_{};

        zlgui::button::ClickButton bypass_button_;
        std::atomic<float>* filter_status_ptr_{nullptr};

        zlgui::button::ClickButton solo_button_;

        zlgui::button::ClickButton close_button_;

        zlgui::combobox::CompactCombobox ftype_box_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> ftype_attachment_;
        std::atomic<float>* ftype_ptr_{nullptr};
        int c_ftype_{-1};

        zlgui::combobox::CompactCombobox lr_box_;
        juce::DrawableComponent mono_icon_;
        std::unique_ptr<zlgui::attachment::ComboBoxAttachment<true>> lr_attachment_;

        zlgui::slider::CompactLinearSlider<false, false, false> freq_slider_;
        std::unique_ptr<zlgui::attachment::SliderAttachment<true>> freq_attachment_;

        void updateTransformation();

        void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    };
}
