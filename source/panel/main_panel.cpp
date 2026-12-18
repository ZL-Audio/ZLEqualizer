// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "main_panel.hpp"

namespace zlpanel {
    MainPanel::MainPanel(PluginProcessor& p, zlgui::UIState& base, const multilingual::TooltipLanguage language) :
        p_ref_(p), base_(base),
        tooltip_helper_(language),
        refresh_handler_(zlstate::PTargetRefreshSpeed::kRates[base_.getRefreshRateID()]),
        curve_panel_(p, base, tooltip_helper_),
        control_panel_(p, base, curve_panel_.getMatchFFTPanel(), tooltip_helper_),
        extra_dynamic_panel_(p, base, tooltip_helper_),
        preset_browser_(p, base, tooltip_helper_),
        ui_setting_panel_(p, base_),
        tooltip_target_(),
        tooltip_laf_(base_.gui, zlgui::tooltip::TooltipLookAndFeel::Style::kShadowed),
        tooltip_window_(base_.gui, &tooltip_target_) {
        base_.getPanelValueTree().addListener(this);

        addAndMakeVisible(curve_panel_);
        addAndMakeVisible(control_panel_);
        extra_dynamic_panel_.setBufferedToImage(true);
        addChildComponent(extra_dynamic_panel_);
        ui_setting_panel_.setBufferedToImage(true);
        addChildComponent(ui_setting_panel_);
        preset_browser_.setBufferedToImage(true);
        addChildComponent(preset_browser_);
        tooltip_target_.setInterceptsMouseClicks(false, false);
        addAndMakeVisible(tooltip_target_);

        tooltip_window_.setLookAndFeel(&tooltip_laf_);
        tooltip_window_.setOpaque(false);
        tooltip_window_.setBufferedToImage(true);
        repaintCallBackSlow();
    }

    MainPanel::~MainPanel() {
        base_.getPanelValueTree().removeListener(this);
    }

    void MainPanel::resized() {
        auto bound = getLocalBounds();

        // set actual width/height
        {
            const auto height = static_cast<float>(bound.getHeight());
            const auto width = static_cast<float>(bound.getWidth());
            if (height < width * kHoWMin) {
                bound.setHeight(static_cast<int>(std::ceil(width * kHoWMin)));
            }
        }
        // calculate actual font size
        const auto base_font_size = static_cast<float>(bound.getWidth()) * kFontSizeOverWidth;
        const auto requested_size = base_.gui.getFontMode() == 0
            ? base_font_size * base_.gui.getFontScale() : base_.gui.getStaticFontSize();
        const auto font_size = std::clamp(requested_size, base_font_size * .25f,
                                          base_font_size * zlstate::PFontScale::kMaxV);
        base_.gui.setFontSize(font_size);
        const auto main_bound = bound;
        const auto top_height = getTopPanelHeight(font_size);
        tooltip_target_.setBounds(0, top_height, bound.getWidth(), bound.getHeight() - top_height);
        // set control panel bound
        auto control_bound = bound;
        control_bound.removeFromBottom(getBottomPadding(base_.gui.getFontSize()));
        control_bound = control_bound.removeFromBottom(control_panel_.getIdealHeight());
        control_bound = control_bound.withSizeKeepingCentre(control_panel_.getIdealWidth(), control_bound.getHeight());
        control_panel_.setBounds(control_bound);
        const auto extra_dynamic_height = extra_dynamic_panel_.getIdealHeight();
        const auto extra_dynamic_width = extra_dynamic_panel_.getIdealWidth();
        extra_dynamic_panel_.setBounds({control_bound.getRight() - extra_dynamic_width,
                                        control_bound.getY() - extra_dynamic_height,
                                        extra_dynamic_width, extra_dynamic_height});

        if (curve_panel_.getBounds() == bound) {
            curve_panel_.resized();
        } else {
            curve_panel_.setBounds(bound);
        }

        const auto padding = getPaddingSize(font_size);
        const auto setting_width = juce::jmax(0, juce::jmin(ui_setting_panel_.getIdealWidth(),
                                                            main_bound.getWidth() - 4 * padding));
        const auto setting_height = juce::jmax(0, juce::jmin(ui_setting_panel_.getIdealHeight(),
                                                             main_bound.getHeight() - 4 * padding));
        ui_setting_panel_.setBounds(main_bound.withSizeKeepingCentre(setting_width, setting_height));

        const auto preset_width = juce::jmax(0, juce::jmin(preset_browser_.getIdealWidth(),
                                                           main_bound.getWidth() - 4 * padding));
        const auto preset_height = juce::jmax(0, juce::jmin(preset_browser_.getIdealHeight(),
                                                            main_bound.getHeight() - 4 * padding));
        preset_browser_.setBounds(main_bound.withSizeKeepingCentre(preset_width, preset_height));
    }

    void MainPanel::repaintCallBack(const double time_stamp) {
        if (refresh_handler_.tick(time_stamp)) {
            if (time_stamp < previous_time_stamp_ || time_stamp - previous_time_stamp_ > 0.1) {
                previous_time_stamp_ = time_stamp;
                repaintCallBackSlow();
            }
            // update selected band
            if (c_band_ != base_.getSelectedBand()) {
                c_band_ = base_.getSelectedBand();
                extra_dynamic_panel_.updateBand();
                control_panel_.updateBand();
                curve_panel_.updateBand();
            }
            if (ui_setting_panel_.isVisible()) {
                ui_setting_panel_.flushPendingScroll();
            }
            if (preset_browser_.isVisible()) {
                preset_browser_.flushPendingScroll();
            }
            curve_panel_.repaintCallBack();
            control_panel_.repaintCallBack();
            const auto c_refresh_rate = refresh_handler_.getActualRefreshRate();
            if (std::abs(c_refresh_rate - refresh_rate_) > 0.1) {
                refresh_rate_ = c_refresh_rate;
                curve_panel_.getFFTPanel().setRefreshRate(static_cast<float>(refresh_rate_));
            }
        }
    }

    void MainPanel::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property) {
        if (base_.isPanelIdentifier(zlgui::PanelSettingIdx::kUISettingPanel, property)) {
            const auto ui_setting_visibility = static_cast<bool>(
                base_.getPanelProperty(zlgui::PanelSettingIdx::kUISettingPanel));
            ui_setting_panel_.setVisible(ui_setting_visibility);
            if (ui_setting_visibility) {
                ui_setting_panel_.toFront(false);
            }
        }
    }

    void MainPanel::repaintCallBackSlow() {
        const auto mono = p_ref_.getMonoInputs();
        if (mono.main != base_.mono_inputs.main) {
            base_.mono_inputs.main = mono.main;
            control_panel_.setMainMono(mono.main);
            curve_panel_.setMainMono(mono.main);
        }
        if (mono.side != base_.mono_inputs.side) {
            base_.mono_inputs.side = mono.side;
            control_panel_.setSideMono(mono.side);
        }
        // update sample rate
        const auto sample_rate = p_ref_.getAtomicSampleRate();
        if (std::abs(sample_rate - c_sample_rate_) > 1.0) {
            c_sample_rate_ = sample_rate;
            curve_panel_.updateSampleRate(sample_rate);
            control_panel_.updateSampleRate(sample_rate);
        }
        // sub slow callbacks
        extra_dynamic_panel_.repaintCallBackSlow();
        control_panel_.repaintCallBackSlow();
        curve_panel_.repaintCallBackSlow();
    }

    void MainPanel::startThreads() {
        curve_panel_.startThreads();
    }

    void MainPanel::stopThreads() {
        curve_panel_.stopThreads();
        curve_panel_.closeMatch();
    }
}
