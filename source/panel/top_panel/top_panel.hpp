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

#include "../../gui/attachment/button_attachment.hpp"
#include "../../gui/attachment/combobox_attachment.hpp"
#include "../../gui/attachment/component_updater.hpp"
#include "../../gui/button/click_button/click_button.hpp"
#include "../../gui/combobox/compact_combobox/compact_combobox.hpp"
#include "logo_panel.hpp"
#include "output_label.hpp"
#include "analyzer_label.hpp"

namespace zlpanel {
    class TopPanel final : public juce::Component {
    public:
        explicit TopPanel(PluginProcessor& p, zlgui::UIState& base,
                          multilingual::TooltipHelper& tooltip_helper);

        void paint(juce::Graphics& g) override;

        int getIdealHeight() const;

        int getOutputLabelX() const;

        void resized() override;

        void repaintCallbackSlow();

        void closeMatch();

        void syncMatchButton(const bool open) {
            match_button_.getButton().setToggleState(open, juce::dontSendNotification);
        }

        void setScaleGradientWidth(float width);

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState &base_;
        zlgui::attachment::ComponentUpdater updater_;
        float scale_gradient_width_{0.f};
        LogoPanel logo_panel_;
        OutputLabel output_label_;
        AnalyzerLabel analyzer_label_;

        zlgui::combobox::CompactCombobox fstruct_box_;
        zlgui::attachment::ComboBoxAttachment<true> fstruct_attach_;

        zlgui::button::ClickButton preset_button_;

        zlgui::button::ClickButton bypass_button_;
        zlgui::attachment::ButtonAttachment<true> bypass_attach_;

        zlgui::button::ClickButton ext_button_;
        zlgui::attachment::ButtonAttachment<true> ext_attach_;

        zlgui::button::ClickButton match_button_;
    };
}
