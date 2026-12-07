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
#include "../../gui/attachment/component_updater.hpp"
#include "../../gui/attachment/slider_attachment.hpp"
#include "../../gui/label/name_look_and_feel.hpp"
#include "../../gui/slider/extra_slider/snapping_slider.hpp"
#include "../helper/helper.hpp"
#include "../multilingual/tooltip_helper.hpp"
#include "../background/panel_background.hpp"

namespace zlpanel {
    class OutputLabel final : public juce::Component,
                              public juce::SettableTooltipClient,
                              private juce::ValueTree::Listener {
    public:
        explicit OutputLabel(PluginProcessor& p, zlgui::UIState& base,
                             const multilingual::TooltipHelper& tooltip_helper);

        ~OutputLabel() override;

        void resized() override;

        void repaintCallbackSlow();

        int getIdealWidth() const;

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        zlgui::attachment::ComponentUpdater updater_;

        PanelBackground control_background_;

        zlgui::label::NameLookAndFeel label_laf_;
        juce::Label gain_label_;
        juce::Label scale_label_;

        std::atomic<float>& scale_ref_;
        float c_scale_{1000.0};

        double c_gain_db_{1000.0};

        bool is_over_{false};

        int wheel_split_x_{0};

        static constexpr float kScaleTextWidthScale = 4.5f;
        static constexpr float kGainTextWidthScale = 5.f;

        zlgui::slider::SnappingSlider<> gain_slider_;
        zlgui::attachment::SliderAttachment<true> gain_attach_;

        zlgui::slider::SnappingSlider<> scale_slider_;
        zlgui::attachment::SliderAttachment<true> scale_attach_;

        void checkUpdate();

        static std::string floatToStringSnprintf(const float value, const int precision = 1) {
            char buffer[32];
            snprintf(buffer, sizeof(buffer), "%.*f", precision, value);
            return {buffer};
        }

        void mouseDown(const juce::MouseEvent&) override;

        void mouseEnter(const juce::MouseEvent&) override;

        void mouseExit(const juce::MouseEvent&) override;

        void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override;

        void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property) override;

        void updateAlpha(bool is_panel_open);
    };
}
