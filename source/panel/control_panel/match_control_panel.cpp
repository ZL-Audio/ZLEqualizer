// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "match_control_panel.hpp"
#include "../helper/value_format.hpp"
#include "match_preset_csv.hpp"
#include "BinaryData.h"

namespace zlpanel {
    namespace {
        juce::File getLegacyPresetDirectory() {
            return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("Audio")
                .getChildFile("Presets")
                .getChildFile(JucePlugin_Manufacturer)
                .getChildFile(JucePlugin_Name)
                .getChildFile("Match Presets");
        }

        juce::Result ensureDirectoryExists(const juce::File& directory) {
            if (directory.isDirectory()) {
                return juce::Result::ok();
            }

            const auto parent = directory.getParentDirectory();
            if (parent == directory) {
                return juce::Result::fail("Could not find a parent directory");
            }
            if (const auto result = ensureDirectoryExists(parent); result.failed()) {
                return result;
            }

            const auto result = directory.createDirectory();
            return result.wasOk() || directory.isDirectory() ? juce::Result::ok() : result;
        }

        juce::Result migrateLegacyPresets(const juce::File& destination) {
            const auto legacy = getLegacyPresetDirectory();
            if (!legacy.isDirectory() || destination.exists()) {
                return juce::Result::ok();
            }

            const auto parent = destination.getParentDirectory();
            if (const auto result = ensureDirectoryExists(parent); result.failed()) {
                return result;
            }

            const auto temporary = parent.getNonexistentChildFile(".Match Preset Migration", {}, false);
            if (!legacy.copyDirectoryTo(temporary)) {
                [[maybe_unused]] const auto flag = temporary.deleteRecursively();
                return juce::Result::fail("Could not copy the existing match presets");
            }
            if (!temporary.moveFileTo(destination)) {
                [[maybe_unused]] const auto flag = temporary.deleteRecursively();
                return destination.isDirectory()
                    ? juce::Result::ok()
                    : juce::Result::fail("Could not finish moving the existing match presets");
            }
            return juce::Result::ok();
        }
    }

    MatchControlPanel::MatchControlPanel(PluginProcessor& p, zlgui::UIState& base,
                                         MatchFFTPanel& match_fft_panel,
                                         const multilingual::TooltipHelper& tooltip_helper) :
        p_ref_(p), base_(base),
        match_fft_panel_(match_fft_panel),
        control_background_(base),
        save_button_(base.gui,
                     juce::Drawable::createFromImageData(BinaryData::save_svg, BinaryData::save_svgSize),
                     false, tooltip_helper.getToolTipText(multilingual::kEQMatchSave)),
        draw_button_(base.gui,
                     juce::Drawable::createFromImageData(BinaryData::draw_svg, BinaryData::draw_svgSize),
                     true, tooltip_helper.getToolTipText(multilingual::kEQMatchDiffDraw)),
        target_box_({"Side", "Preset", "Flat", "Balanced", "Natural"}, base.gui,
                    tooltip_helper.getToolTipText(multilingual::kEQMatchTarget),
                    {tooltip_helper.getToolTipText(multilingual::kEQMatchTargetSide),
                     tooltip_helper.getToolTipText(multilingual::kEQMatchTargetPreset),
                     tooltip_helper.getToolTipText(multilingual::kEQMatchTargetFlat),
                     tooltip_helper.getToolTipText(multilingual::kEQMatchTargetBalanced),
                     tooltip_helper.getToolTipText(multilingual::kEQMatchTargetNatural)}),
        label_laf_(base.gui),
        shift_label_("", "Shift"),
        shift_slider_("", base.gui,
                      tooltip_helper.getToolTipText(multilingual::kEQMatchDiffShift)),
        scale_label_("", "Scale"),
        scale_slider_("", base.gui,
                      tooltip_helper.getToolTipText(multilingual::kEQMatchDiffSmooth)),
        slope_label_("", "Tilt"),
        slope_slider_("", base.gui,
                      tooltip_helper.getToolTipText(multilingual::kEQMatchDiffSlope)),
        limit_combobox_({"6 dB", "12 dB", "30 dB", "Inf"}, base.gui,
                        tooltip_helper.getToolTipText(multilingual::kEQMatchLimit)),
        fit_start_button_(base.gui,
                          juce::Drawable::createFromImageData(BinaryData::start_svg, BinaryData::start_svgSize),
                          false, tooltip_helper.getToolTipText(multilingual::kEQMatchFit)),
        fit_reset_button_(base.gui,
                          juce::Drawable::createFromImageData(
                              BinaryData::reset_svg, BinaryData::reset_svgSize),
                          false, tooltip_helper.getToolTipText(multilingual::kEQMatchReset)),
        num_band_slider_("", base.gui,
                         tooltip_helper.getToolTipText(multilingual::kEQMatchNumBand)) {
        juce::ignoreUnused(p_ref_);

        control_background_.setBufferedToImage(true);
        addAndMakeVisible(control_background_);

        save_button_.getButton().onClick = [this]() {
            saveToPreset();
        };
        addAndMakeVisible(save_button_);

        draw_button_.getButton().onClick = [this]() {
            match_fft_panel_.setDiffDrawOn(draw_button_.getToggleState());
        };
        addAndMakeVisible(draw_button_);

        target_box_.getBox().onChange = [this]() {
            const auto mode = static_cast<MatchFFTPanel::SideMode>(target_box_.getBox().getSelectedItemIndex());
            if (mode == MatchFFTPanel::SideMode::kPreset) {
                loadFromPreset();
            } else {
                setTargetMode(mode);
            }
        };
        addAndMakeVisible(target_box_);

        shift_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(
            -30.0, 30.0, 0.1));
        shift_slider_.getSlider().setDoubleClickReturnValue(true, 0.);
        shift_slider_.getSlider().setValue(0.0, juce::dontSendNotification);
        match_fft_panel_.setDiffShift(0.f);
        shift_slider_.getSlider().onValueChange = [this]() {
            match_fft_panel_.setDiffShift(static_cast<float>(shift_slider_.getSlider().getValue()));
        };

        scale_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(
            0.0, 1.0, 0.01));
        scale_slider_.getSlider().setDoubleClickReturnValue(true, 1.0);
        scale_slider_.getSlider().setValue(1.0, juce::dontSendNotification);
        match_fft_panel_.setDiffScale(1.f);
        scale_slider_.getSlider().onValueChange = [this]() {
            match_fft_panel_.setDiffScale(static_cast<float>(scale_slider_.getSlider().getValue()));
        };

        slope_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(
            -4.5, 4.5, 0.1));
        slope_slider_.getSlider().setDoubleClickReturnValue(true, 0.);
        slope_slider_.getSlider().setValue(0.0, juce::dontSendNotification);
        match_fft_panel_.setDiffSlope(0.f);
        slope_slider_.getSlider().onValueChange = [this]() {
            match_fft_panel_.setDiffSlope(static_cast<float>(slope_slider_.getSlider().getValue()));
        };

        label_laf_.setFontScale(1.5f);
        for (auto& l : {&shift_label_, &scale_label_, &slope_label_}) {
            l->setLookAndFeel(&label_laf_);
            l->setJustificationType(juce::Justification::centred);
            addAndMakeVisible(l);
        }

        for (auto& s : {&shift_slider_, &scale_slider_, &slope_slider_}) {
            addAndMakeVisible(s);
        }

        limit_combobox_.getBox().onChange = [this]() {
            constexpr std::array<float, 4> kLimits{6.f, 12.f, 30.f, 300.f};
            const auto selected_index = static_cast<size_t>(
                std::max(limit_combobox_.getBox().getSelectedItemIndex(), 0));
            match_fft_panel_.setMatchLimit(kLimits[selected_index]);
        };
        addAndMakeVisible(limit_combobox_);

        fit_start_button_.getButton().onClick = [this]() { startFit(); };
        addAndMakeVisible(fit_start_button_);

        fit_reset_button_.getButton().onClick = [this]() {
            resetMatch();
        };
        addAndMakeVisible(fit_reset_button_);

        num_band_slider_.getSlider().setNormalisableRange(juce::NormalisableRange<double>(
            0.0, static_cast<double>(zlp::kBandNum), 1.0));
        num_band_slider_.getSlider().onValueChange = [this]() {
            match_fft_panel_.updateMatchNumBand(static_cast<size_t>(
                std::round(num_band_slider_.getSlider().getValue())));
        };
        addChildComponent(num_band_slider_);

        draw_button_.getButton().setToggleState(true, juce::dontSendNotification);
        match_fft_panel_.setDiffDrawOn(true);
        setTargetMode(MatchFFTPanel::SideMode::kBalance);
        limit_combobox_.getBox().setSelectedItemIndex(1, juce::dontSendNotification);
        match_fft_panel_.setMatchLimit(12.f);

        base_.getPanelValueTree().addListener(this);
        lookAndFeelChanged();
    }

    MatchControlPanel::~MatchControlPanel() {
        base_.getPanelValueTree().removeListener(this);
    }

    int MatchControlPanel::getIdealHeight() const {
        const auto font_size = base_.gui.getFontSize();
        const auto button_size = getButtonSize(font_size);
        const auto padding = getPaddingSize(font_size);

        return 4 * padding + 2 * (padding / 2) + 3 * button_size;
    }

    int MatchControlPanel::getIdealWidth() const {
        const auto font_size = base_.gui.getFontSize();
        const auto small_slider_width = getSmallSliderWidth(font_size);
        const auto button_size = getButtonSize(font_size);
        const auto padding = getPaddingSize(font_size);

        return 6 * padding + 2 * (padding / 2) + 3 * small_slider_width + 2 * button_size;
    }

    void MatchControlPanel::lookAndFeelChanged() {
        const auto style = base_.gui.getValueStyle();
        value_format::kMatchShift.applyTo(shift_slider_, style);
        value_format::kMatchScale.applyTo(scale_slider_, style);
        value_format::kMatchTilt.applyTo(slope_slider_, style);
        value_format::kMatchNumBands.applyTo(num_band_slider_, style);
    }

    void MatchControlPanel::resized() {
        const auto font_size = base_.gui.getFontSize();
        const auto small_slider_width = getSmallSliderWidth(font_size);
        const auto box_height = getBoxHeight(font_size);
        const auto button_size = getButtonSize(font_size);
        const auto padding = getPaddingSize(font_size);

        auto bound = getLocalBounds();
        control_background_.setBounds(bound);

        bound.reduce(padding + padding / 2, padding + padding / 2);
        {
            auto temp_bound = bound.removeFromLeft(small_slider_width + padding);
            const auto box_bound = temp_bound.removeFromBottom(temp_bound.getHeight() / 2);
            target_box_.setBounds(box_bound.withSizeKeepingCentre(box_bound.getWidth(), box_height));
            temp_bound.removeFromBottom(padding);
            const auto button_bound1 = temp_bound.removeFromLeft(temp_bound.getWidth() / 2);
            save_button_.setBounds(button_bound1.withSizeKeepingCentre(button_size, button_size));
            draw_button_.setBounds(temp_bound.withSizeKeepingCentre(button_size, button_size));
        }
        bound.removeFromLeft(padding);
        {
            auto temp_bound = bound.removeFromLeft(small_slider_width + 2 * button_size);
            {
                auto t_bound = temp_bound.removeFromTop(button_size);
                shift_label_.setBounds(t_bound.removeFromLeft(small_slider_width));
                shift_slider_.setBounds(t_bound);
                shift_slider_.getSlider().setMouseDragSensitivity(small_slider_width);
            }
            temp_bound.removeFromTop(padding);
            {
                auto t_bound = temp_bound.removeFromTop(button_size);
                scale_label_.setBounds(t_bound.removeFromLeft(small_slider_width));
                scale_slider_.setBounds(t_bound);
                scale_slider_.getSlider().setMouseDragSensitivity(small_slider_width);
            }
            temp_bound.removeFromTop(padding);
            {
                auto t_bound = temp_bound.removeFromTop(button_size);
                slope_label_.setBounds(t_bound.removeFromLeft(small_slider_width));
                slope_slider_.setBounds(t_bound);
                slope_slider_.getSlider().setMouseDragSensitivity(small_slider_width);
            }
        }
        bound.removeFromLeft(padding);
        {
            auto temp_bound = bound.removeFromLeft(small_slider_width + padding);
            {
                const auto box_bound = temp_bound.removeFromTop(button_size);
                limit_combobox_.setBounds(box_bound.withSizeKeepingCentre(box_bound.getWidth(), box_height));
            }
            temp_bound.removeFromTop(padding);
            {
                auto t_bound = temp_bound.removeFromTop(button_size);
                const auto button_bound1 = t_bound.removeFromLeft(t_bound.getWidth() / 2);
                fit_start_button_.setBounds(button_bound1.withSizeKeepingCentre(button_size, button_size));
                fit_reset_button_.setBounds(t_bound.withSizeKeepingCentre(button_size, button_size));
            }
            temp_bound.removeFromTop(padding);
            {
                num_band_slider_.setBounds(temp_bound);
                num_band_slider_.getSlider().setMouseDragSensitivity(small_slider_width);
            }
        }
    }

    void MatchControlPanel::visibilityChanged() {
        if (!isVisible()) {
            return;
        }
        [[maybe_unused]] const auto migration_result = migrateLegacyPresets(kPresetDirectory);
        [[maybe_unused]] const auto creation_result = ensureDirectoryExists(kPresetDirectory);

        resetMatch();
    }

    void MatchControlPanel::clearAllBands() const {
        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            const auto band_s = std::to_string(band);
            band_helper::turnOffBand(p_ref_, band);
            auto* stereo_para = p_ref_.parameters_.getParameter(zlp::PLRMode::kID + band_s);
            updateValue(stereo_para, 0.f);
            band_helper::turnOnOffDynamic(p_ref_, base_, band, false, 0.f);
        }
    }

    void MatchControlPanel::setTargetMode(const MatchFFTPanel::SideMode mode) {
        target_mode_ = mode;
        target_box_.getBox().setSelectedItemIndex(static_cast<int>(mode), juce::dontSendNotification);
        match_fft_panel_.setSideMode(mode);
    }

    bool MatchControlPanel::startFit() const {
        if (!isVisible() || isFitting() || !isDiffReady()) {
            return false;
        }
        clearAllBands();
        base_.setPanelProperty(zlgui::PanelSettingIdx::kMaximumNumBand, 0.0);
        base_.setPanelProperty(zlgui::PanelSettingIdx::kSuggestedNumBand, 0.0);
        base_.setPanelProperty(zlgui::PanelSettingIdx::kMatchPanel, 2.0);
        match_fft_panel_.setMatchPhase(MatchFFTPanel::MatchPhase::kMatch);
        return true;
    }

    void MatchControlPanel::resetMatch() const {
        const auto status_value = static_cast<double>(
            base_.getPanelProperty(zlgui::PanelSettingIdx::kMatchPanel));
        match_fft_panel_.resetAnalyzer();
        if (status_value > 1.5) {
            clearAllBands();
        }
        base_.setPanelProperty(zlgui::PanelSettingIdx::kMaximumNumBand, 0.0);
        base_.setPanelProperty(zlgui::PanelSettingIdx::kSuggestedNumBand, 0.0);
        base_.setPanelProperty(zlgui::PanelSettingIdx::kMatchPanel, 1.0);
    }

    void MatchControlPanel::saveToPreset(const PresetCallback& on_complete) {
        chooser_ = std::make_unique<juce::FileChooser>(
            "Save the match preset...", kPresetDirectory.getChildFile("match.csv"), "*.csv",
            true, false, nullptr);
        constexpr auto setting_save_flags = juce::FileBrowserComponent::saveMode |
            juce::FileBrowserComponent::warnAboutOverwriting;
        chooser_->launchAsync(setting_save_flags, [this, on_complete](const juce::FileChooser& chooser) {
            if (chooser.getResults().isEmpty()) {
                juce::NullCheckedInvocation::invoke(on_complete, "Save cancelled");
                return;
            }
            match_fft_panel_.saveToPreset(preset_freqs_, preset_dbs_);
            if (preset_freqs_.size() < 2 || preset_freqs_.size() != preset_dbs_.size()) {
                juce::NullCheckedInvocation::invoke(on_complete, "No target curve to save");
                return;
            }
            juce::String csv;
            for (size_t i = 0; i < preset_freqs_.size(); ++i) {
                csv << juce::String(preset_freqs_[i]) << "," << juce::String(preset_dbs_[i]) << "\n";
            }
            const auto preset_file = chooser.getResult().withFileExtension("csv");
            // keep the previous preset if writing the new curve fails
            const juce::TemporaryFile temporary(preset_file);
            const auto saved = temporary.getFile().appendText(csv, false, false, "\n")
                && temporary.getFile().getSize() == static_cast<juce::int64>(csv.getNumBytesAsUTF8())
                && temporary.overwriteTargetFileWithTemporary();
            juce::NullCheckedInvocation::invoke(on_complete, saved
                                                ? "Saved " + preset_file.getFileName()
                                                : "Could not save the match preset");
        });
    }

    void MatchControlPanel::loadFromPreset(const PresetCallback& on_complete) {
        chooser_ = std::make_unique<juce::FileChooser>(
            "Load the match preset...", kPresetDirectory, "*.csv",
            true, false, nullptr);
        constexpr auto setting_open_flags = juce::FileBrowserComponent::openMode |
            juce::FileBrowserComponent::canSelectFiles;
        chooser_->launchAsync(setting_open_flags, [this, on_complete](const juce::FileChooser& chooser) {
            // keep the current target until the preset is validated
            target_box_.getBox().setSelectedItemIndex(static_cast<int>(target_mode_), juce::dontSendNotification);
            if (chooser.getResults().isEmpty()) {
                juce::NullCheckedInvocation::invoke(on_complete, "Load cancelled");
                return;
            }
            const juce::File preset_file(chooser.getResult());
            juce::FileInputStream input(preset_file);
            if (!input.openedOk()) {
                juce::NullCheckedInvocation::invoke(on_complete, "Could not open the match preset");
                return;
            }
            const auto contents = input.readEntireStreamAsString().toStdString();
            if (input.getStatus().failed()) {
                juce::NullCheckedInvocation::invoke(on_complete, "Could not read the match preset");
                return;
            }
            std::istringstream csv{contents};
            if (!match_preset_csv::parse(csv, preset_freqs_, preset_dbs_)) {
                juce::NullCheckedInvocation::invoke(on_complete, "Invalid match preset");
                return;
            }
            match_fft_panel_.loadFromPreset(preset_freqs_, preset_dbs_);
            setTargetMode(MatchFFTPanel::SideMode::kPreset);
            juce::NullCheckedInvocation::invoke(on_complete, "Loaded " + preset_file.getFileName());
        });
    }

    void MatchControlPanel::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property) {
        if (base_.isPanelIdentifier(zlgui::PanelSettingIdx::kMaximumNumBand, property)) {
            const auto max_num_band = static_cast<double>(
                base_.getPanelProperty(zlgui::PanelSettingIdx::kMaximumNumBand));
            auto& slider = num_band_slider_.getSlider();
            num_band_slider_.setEnabled(max_num_band > 0.0);
            slider.setNormalisableRange({0.0, std::max(1.0, max_num_band), 1.0});
            if (max_num_band <= 0.0) {
                slider.setValue(0.0, juce::dontSendNotification);
                num_band_slider_.updateDisplayValue();
            }
        } else if (base_.isPanelIdentifier(zlgui::PanelSettingIdx::kSuggestedNumBand, property)) {
            const auto suggested_num_band = std::round(static_cast<double>(
                base_.getPanelProperty(zlgui::PanelSettingIdx::kSuggestedNumBand)));
            num_band_slider_.getSlider().setDoubleClickReturnValue(true, suggested_num_band);
            num_band_slider_.getSlider().setValue(suggested_num_band, juce::sendNotificationSync);
        } else if (base_.isPanelIdentifier(zlgui::PanelSettingIdx::kMatchPanel, property)) {
            const auto status_value = static_cast<double>(base_.getPanelProperty(zlgui::PanelSettingIdx::kMatchPanel));
            num_band_slider_.setVisible(status_value > 2.5);
            if (status_value < 0.5) {
                match_fft_panel_.resetAnalyzer();
            }
        }
    }
}
