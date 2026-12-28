// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../../../state/ui_state.hpp"

#include "../../../PluginProcessor.hpp"
#include "../../../gui/attachment/button_attachment.hpp"
#include "../../../gui/attachment/combobox_attachment.hpp"
#include "../../../gui/attachment/component_updater.hpp"
#include "../../../gui/attachment/slider_attachment.hpp"
#include "../../../gui/button/click_button/click_button.hpp"
#include "../../../gui/button/click_text_button/click_text_button.hpp"
#include "../../../gui/combobox/compact_combobox/compact_combobox.hpp"
#include "../../../gui/label/name_look_and_feel.hpp"
#include "../../../gui/slider/compact_linear_slider/compact_linear_slider.hpp"
#include "../../helper/helper.hpp"
#include "../../multilingual/tooltip_helper.hpp"
#include "../../background/panel_background.hpp"

namespace zlpanel {
    class AnalyzerPanel final : public juce::Component,
                                private juce::ValueTree::Listener {
    public:
        explicit AnalyzerPanel(PluginProcessor& p, zlgui::UIState& base,
                               const multilingual::TooltipHelper& tooltip_helper);

        ~AnalyzerPanel() override;

        int getIdealWidth() const;

        int getIdealHeight() const;

        void resized() override;

        void lookAndFeelChanged() override;

        void repaintCallBackSlow();

    private:
        zlgui::UIState& base_;
        zlgui::attachment::ComponentUpdater updater_;

        PanelBackground control_background_;

        zlgui::button::ClickTextButton pre_button_;
        zlgui::attachment::ButtonAttachment<true> pre_attach_;

        zlgui::button::ClickTextButton post_button_;
        zlgui::attachment::ButtonAttachment<true> post_attach_;

        zlgui::button::ClickTextButton side_button_;
        zlgui::attachment::ButtonAttachment<true> side_attach_;

        zlgui::combobox::CompactCombobox speed_box_;
        zlgui::attachment::ComboBoxAttachment<true> speed_attach_;

        zlgui::combobox::CompactCombobox slope_box_;
        zlgui::attachment::ComboBoxAttachment<true> slope_attach_;

        zlgui::combobox::CompactCombobox smooth_oct_value_box_;
        zlgui::attachment::ComboBoxAttachment<true> smooth_oct_value_attach_;
        zlgui::combobox::CompactCombobox smooth_erb_value_box_;
        zlgui::attachment::ComboBoxAttachment<true> smooth_erb_value_attach_;
        zlgui::combobox::CompactCombobox smooth_type_box_;
        zlgui::attachment::ComboBoxAttachment<true> smooth_type_attach_;

        zlgui::button::ClickButton freeze_button_;
        zlgui::attachment::ButtonAttachment<true> freeze_attach_;

        zlgui::combobox::CompactCombobox lr_box_;
        zlgui::attachment::ComboBoxAttachment<true> lr_attachment_;

        zlgui::button::ClickButton collision_button_;
        zlgui::attachment::ButtonAttachment<true> collision_attach_;

        zlgui::label::NameLookAndFeel label_laf_;
        juce::Label strength_label_;
        zlgui::slider::CompactLinearSlider<false, false, false> strength_slider_;
        zlgui::attachment::SliderAttachment<true> strength_attach_;

        zlgui::button::ClickButton value_button_;
        zlgui::attachment::ButtonAttachment<true> value_attach_;

        zlgui::button::ClickButton meter_button_;
        zlgui::attachment::ButtonAttachment<true> meter_attach_;

        void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property) override;
    };
}
