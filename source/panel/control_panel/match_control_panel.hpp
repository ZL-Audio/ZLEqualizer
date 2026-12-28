// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <functional>

#include "../../state/ui_state.hpp"

#include "../../PluginProcessor.hpp"
#include "../../gui/button/click_button/click_button.hpp"
#include "../../gui/combobox/compact_combobox/compact_combobox.hpp"
#include "../../gui/label/name_look_and_feel.hpp"
#include "../../gui/slider/compact_linear_slider/compact_linear_slider.hpp"
#include "../helper/helper.hpp"
#include "../multilingual/tooltip_helper.hpp"

#include "../background/panel_background.hpp"
#include "../curve_panel/curve_panel.hpp"

namespace zlpanel {
    class MatchControlPanel final : public juce::Component,
                                    private juce::ValueTree::Listener {
    public:
        explicit MatchControlPanel(PluginProcessor& p, zlgui::UIState& base,
                                   MatchFFTPanel& match_fft_panel,
                                   const multilingual::TooltipHelper& tooltip_helper);

        ~MatchControlPanel() override;

        int getIdealHeight() const;

        int getIdealWidth() const;

        void resized() override;

        void lookAndFeelChanged() override;

        /**
         * @return the difference curve shift control in dB
         */
        juce::Slider& getShiftSlider() {
            return shift_slider_.getSlider();
        }

        /**
         * @return the difference curve scale, where 1 represents 100%
         */
        juce::Slider& getScaleSlider() {
            return scale_slider_.getSlider();
        }

        /**
         * @return the difference curve tilt control in dB per octave
         */
        juce::Slider& getTiltSlider() {
            return slope_slider_.getSlider();
        }

        /**
         * @return the gain limit selector used when fitting bands
         */
        juce::ComboBox& getLimitBox() {
            return limit_combobox_.getBox();
        }

        /**
         * @return the band count slider only while a fit has adjustable results
         */
        juce::Slider* getNumBandSlider() {
            return hasFit() && num_band_slider_.isEnabled() ? &num_band_slider_.getSlider() : nullptr;
        }

        /**
         * @return the selected target, which may still be updating in the analyzer
         */
        [[nodiscard]] MatchFFTPanel::SideMode getTargetMode() const { return target_mode_; }

        /**
         * update both the target selector and the analyzer
         * @param mode the selected target, using kPreset only after a successful load
         */
        void setTargetMode(MatchFFTPanel::SideMode mode);

        /**
         * @return true while the analyzer is fitting bands
         */
        [[nodiscard]] bool isFitting() const {
            return match_fft_panel_.getMatchPhase() == MatchFFTPanel::MatchPhase::kMatch;
        }

        /**
         * @return true while the analyzer is updating the selected target
         */
        [[nodiscard]] bool isTargetUpdating() const {
            return match_fft_panel_.isTargetUpdating();
        }

        /**
         * @return true when the current difference curve is available for fitting
         */
        [[nodiscard]] bool isDiffReady() const {
            return match_fft_panel_.isDiffReady();
        }

        /**
         * @return true while the panel shows a fit result
         */
        [[nodiscard]] bool hasFit() const {
            return num_band_slider_.isVisible();
        }

        /**
         * replace the current bands only when a difference curve is ready
         * @return true if a new fit started
         */
        bool startFit() const;

        /**
         * restart analysis and clear any fitted bands
         */
        void resetMatch() const;

        /**
         * report the outcome of a native preset dialog to the initiating control
         */
        using PresetCallback = std::function<void(const juce::String&)>;

        /**
         * open the target preset save dialog
         * @param on_complete optional callback for the result or cancellation message
         */
        void saveToPreset(const PresetCallback& on_complete = {});

        /**
         * open the target preset chooser
         * @param on_complete optional callback for the result or cancellation message
         */
        void loadFromPreset(const PresetCallback& on_complete = {});

    private:
        PluginProcessor& p_ref_;
        zlgui::UIState& base_;
        MatchFFTPanel& match_fft_panel_;

        PanelBackground control_background_;

        zlgui::button::ClickButton save_button_;

        zlgui::button::ClickButton draw_button_;

        zlgui::combobox::CompactCombobox target_box_;

        zlgui::label::NameLookAndFeel label_laf_;

        juce::Label shift_label_;
        zlgui::slider::CompactLinearSlider<false, false, false> shift_slider_;

        juce::Label scale_label_;
        zlgui::slider::CompactLinearSlider<false, false, false> scale_slider_;

        juce::Label slope_label_;
        zlgui::slider::CompactLinearSlider<false, false, false> slope_slider_;

        zlgui::combobox::CompactCombobox limit_combobox_;

        zlgui::button::ClickButton fit_start_button_;

        zlgui::button::ClickButton fit_reset_button_;

        zlgui::slider::CompactLinearSlider<false, false, false> num_band_slider_;

        MatchFFTPanel::SideMode target_mode_{MatchFFTPanel::SideMode::kBalance};

        std::unique_ptr<juce::FileChooser> chooser_;
        const juce::File kPresetDirectory =
            juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("ZL Audio")
            .getChildFile(JucePlugin_Name)
            .getChildFile("Match Presets");
        std::vector<float> preset_freqs_, preset_dbs_{};

        void visibilityChanged() override;

        void clearAllBands() const;

        void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property) override;
    };
}
