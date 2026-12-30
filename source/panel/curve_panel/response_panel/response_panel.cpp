// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "response_panel.hpp"

namespace zlpanel {
    ResponsePanel::ResponsePanel(PluginProcessor& p,
                                 zlgui::UIState& base,
                                 const multilingual::TooltipHelper& tooltip_helper) :
        Thread("response"),
        p_ref_(p), base_(base),
        gain_scale_(*p.parameters_.getRawParameterValue(zlp::PGainScale::kID)),
        single_panel_(p, base, message_not_off_indices_),
        sum_panel_(p, base),
        dragger_panel_(p, base, tooltip_helper),
        solo_panel_(p, base),
        eq_max_db_idx_ref_(*p.parameters_NA_.getRawParameterValue(zlstate::PEQMaxDB::kID)) {
        juce::ignoreUnused(base_, tooltip_helper);
        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            const auto band_str = std::to_string(band);
            for (const auto& ID : kIDs) {
                const auto band_ID = ID + band_str;
                p_ref_.parameters_.addParameterListener(band_ID, this);
                parameterChanged(band_ID,
                                 p_ref_.parameters_.getRawParameterValue(band_ID)->load(std::memory_order::relaxed));
            }
        }
        p_ref_.parameters_.addParameterListener(zlp::PGainScale::kID, this);

        base_mags_.resize(zlp::kBandNum);
        target_mags_.resize(zlp::kBandNum);
        dynamic_powers_.resize(zlp::kBandNum);
        for (auto& indices : on_lr_indices_) {
            indices.reserve(zlp::kBandNum);
        }
        addAndMakeVisible(single_panel_);
        addAndMakeVisible(sum_panel_);
        addAndMakeVisible(dragger_panel_);
        dragger_panel_.addChildComponent(solo_panel_);
        solo_panel_.setAlwaysOnTop(true);
        dragger_panel_.getFloatPopPanel().setAlwaysOnTop(true);
        dragger_panel_.getFloatPopPanel().toFront(false);
        dragger_panel_.getRightClickPanel().setAlwaysOnTop(true);
        dragger_panel_.getRightClickPanel().toFront(false);
        setInterceptsMouseClicks(false, true);
    }

    ResponsePanel::~ResponsePanel() {
        dragger_panel_.removeChildComponent(&solo_panel_);
        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            const auto band_str = std::to_string(band);
            for (const auto& ID : kIDs) {
                p_ref_.parameters_.removeParameterListener(ID + band_str, this);
            }
        }
        p_ref_.parameters_.removeParameterListener(zlp::PGainScale::kID, this);
    }

    bool ResponsePanel::getDraggedBandValues(const juce::Component* component, double& frequency, float& gain) {
        auto band = base_.getSelectedBand();
        const auto target = band < zlp::kBandNum && component == &dragger_panel_.getTargetDragger().getButton();
        const auto side = band < zlp::kBandNum && component == &dragger_panel_.getSideDragger().getButton();
        if (!target && !side) {
            for (band = 0; band < zlp::kBandNum; ++band) {
                if (component == &dragger_panel_.getDragger(band).getButton()) {
                    break;
                }
            }
        }
        if (band >= zlp::kBandNum) {
            return false;
        }
        const auto suffix = std::to_string(band);
        if (getValue(p_ref_.parameters_, zlp::PFilterStatus::kID + suffix) <= .5f) {
            return false;
        }
        frequency = getValue(p_ref_.parameters_, (side ? zlp::PSideFreq::kID : zlp::PFreq::kID) + suffix);
        gain = getValue(p_ref_.parameters_, (target ? zlp::PTargetGain::kID : zlp::PGain::kID) + suffix);
        return std::isfinite(frequency) && std::isfinite(gain);
    }

    void ResponsePanel::paint(juce::Graphics& g) {
        const auto should_alpha = static_cast<float>(base_.getPanelProperty(zlgui::kCurveShouldTransparent)) > .5f;
        if (should_alpha) {
            g.beginTransparencyLayer(.5f);
        }
        single_panel_.paintDifferentStereo(g);
        sum_panel_.paintDifferentStereo(g);
        single_panel_.paintSameStereo(g);
        sum_panel_.paintSameStereo(g);
        if (should_alpha) {
            g.endTransparencyLayer();
        }
    }

    void ResponsePanel::resized() {
        const auto bound = getLocalBounds();
        const auto font_size = base_.gui.getFontSize();
        const auto bottom_height = getBottomAreaHeight(font_size);
        single_panel_.setBounds(bound);
        sum_panel_.setBounds(bound);
        dragger_panel_.setBounds(bound);
        solo_panel_.setBounds(bound);
        side_y_ = static_cast<float>(bound.getHeight() - bottom_height) - font_size * kDraggerScale * .5f;
        width_.store(static_cast<float>(bound.getWidth()), std::memory_order::relaxed);
        height_.store(static_cast<float>(bound.getHeight()), std::memory_order::relaxed);
        font_size_.store(base_.gui.getFontSize(), std::memory_order::relaxed);
        to_update_bound_.signal();
    }

    void ResponsePanel::repaintCallBack() {
        updateDraggerPositions();
        updateDrawingParas();
        dragger_panel_.repaintCallBack();
    }

    void ResponsePanel::updateDraggerPositions() {
        updateSoloPosition();
        if (!message_to_update_draggers_total_.check()) {
            return;
        }
        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            if (message_to_update_draggers_[band].check()) {
                const auto filter_type = empty_[band].getFilterType();
                dragger_panel_.updateFilterType(band, filter_type);
                dragger_panel_.getDragger(band).updateButton(
                {points_[band][0].load(std::memory_order::relaxed),
                 points_[band][4].load(std::memory_order::relaxed)});
            }
        }
        updateFloatingPosition();
        updateTargetPosition();
        updateSidePosition();
    }

    void ResponsePanel::updateSoloPosition() {
        if (!solo_panel_.isVisible()) {
            return;
        }
        if (const auto band = base_.getSelectedBand(); band < zlp::kBandNum) {
            if (solo_panel_.isSoloSide()) {
                solo_panel_.updateX(side_points_[band][1].load(std::memory_order::relaxed),
                                    side_points_[band][2].load(std::memory_order::relaxed));
            } else {
                solo_panel_.updateX(points_[band][1].load(std::memory_order::relaxed),
                                    points_[band][2].load(std::memory_order::relaxed));
            }
        }
    }

    void ResponsePanel::updateTargetPosition() {
        if (const auto band = base_.getSelectedBand(); band < zlp::kBandNum) {
            dragger_panel_.getTargetDragger().updateButton(
            {points_[band][0].load(std::memory_order::relaxed),
             points_[band][5].load(std::memory_order::relaxed)});
        }
    }

    void ResponsePanel::updateSidePosition() {
        if (const auto band = base_.getSelectedBand(); band < zlp::kBandNum) {
            dragger_panel_.getSideDragger().updateButton(
            {side_points_[band][0].load(std::memory_order::relaxed),
             side_y_});
        }
    }

    void ResponsePanel::updateFloatingPosition() {
        if (const auto band = base_.getSelectedBand(); band < zlp::kBandNum) {
            const auto x = points_[band][0].load(std::memory_order::relaxed);
            dragger_panel_.getFloatPopPanel().updatePosition(
                {x, points_[band][4].load(std::memory_order::relaxed)},
                {x, points_[band][5].load(std::memory_order::relaxed)});
        }
    }

    void ResponsePanel::updateDrawingParas() {
        if (!message_to_update_panels_.check()) {
            return;
        }
        displayed_dynamic_ons_.pull();
        const auto& displayed_dynamic_ons = displayed_dynamic_ons_.getReader();
        message_not_off_indices_.clear();
        const auto selected_band = base_.getSelectedBand();
        const auto main_mono = base_.mono_inputs.main;
        const auto selected_lr_mode = !main_mono && selected_band < zlp::kBandNum
            ? lr_modes_[selected_band].load(std::memory_order::relaxed)
            : zlp::kStereo;
        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            const auto filter_status = filter_status_[band].load(std::memory_order::relaxed);
            if (filter_status != zlp::FilterStatus::kOff) {
                message_not_off_indices_.emplace_back(band);
                const auto dynamic_on = displayed_dynamic_ons[band];
                const auto lr_mode = main_mono ? zlp::kStereo : lr_modes_[band].load(std::memory_order::relaxed);
                const auto is_same_stereo = selected_band < zlp::kBandNum ? lr_mode == selected_lr_mode : true;
                single_panel_.updateDrawingParas(band, filter_status, dynamic_on, is_same_stereo);
                dragger_panel_.updateDrawingParas(band, filter_status, dynamic_on, is_same_stereo, lr_mode);
                dragger_panel_.getDragger(band).updateButton(
                {points_[band][0].load(std::memory_order::relaxed),
                 points_[band][4].load(std::memory_order::relaxed)});
            } else {
                single_panel_.updateDrawingParas(band, zlp::FilterStatus::kOff, false, false);
                dragger_panel_.updateDrawingParas(band, zlp::FilterStatus::kOff, false, false, 0);
                dragger_panel_.getDragger(band).updateButton({-1000.f, -1000.f});
            }
        }
        updateFloatingPosition();
        updateTargetPosition();
        updateSidePosition();
        for (int lr = 0; lr < 5; ++lr) {
            if (selected_band < zlp::kBandNum) {
                sum_panel_.updateDrawingParas(lr, lr == selected_lr_mode);
            } else {
                sum_panel_.updateDrawingParas(lr, true);
            }
        }
    }

    void ResponsePanel::repaintCallBackSlow() {
        const auto solo = base_.getSoloWholeIdx();
        if (solo < 2 * zlp::kBandNum) {
            const auto band = solo % zlp::kBandNum;
            const auto side = solo >= zlp::kBandNum;
            if (filter_status_[band].load(std::memory_order::relaxed) == zlp::kOff
                || (side && !isDynamicActive(band))) {
                base_.setSoloWholeIdx(2 * zlp::kBandNum);
            }
        }
        dragger_panel_.repaintCallBackSlow();
    }

    void ResponsePanel::updateBand() {
        message_to_update_panels_.signal();
        dragger_panel_.updateBand();
        solo_panel_.updateBand();
        updateFloatingPosition();
        updateTargetPosition();
        updateSidePosition();
    }

    void ResponsePanel::updateSampleRate(const double sample_rate) {
        sample_rate_.store(sample_rate, std::memory_order::relaxed);
        dragger_panel_.updateSampleRate(sample_rate);
    }

    void ResponsePanel::setMainMono(const bool mono) {
        dragger_panel_.getFloatPopPanel().setMono(mono);
        dragger_panel_.getRightClickPanel().updateActions();
        main_mono_.store(mono, std::memory_order_relaxed);
        to_update_lr_modes_.signal();
    }

    void ResponsePanel::run() {
        while (!threadShouldExit()) {
            const auto flag = wait(-1);
            juce::ignoreUnused(flag);
            if (threadShouldExit()) {
                break;
            }
            const auto update_dynamic_ons = to_update_dynamic_ons_.check();
            updateCurveParas(update_dynamic_ons);
            if (threadShouldExit()) {
                break;
            }
            if (!updateCurveMags()) {
                break;
            }
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                if (!to_update_base_y_flags_[band] && !to_update_target_y_flags_[band]
                    && !to_update_side_y_flags_[band]) {
                    continue;
                }
                single_panel_.run(band, c_filter_status_[band],
                                  to_update_base_y_flags_[band],
                                  to_update_target_y_flags_[band],
                                  xs_, c_k_, c_b_,
                                  base_mags_[band], target_mags_[band],
                                  points_[band][0].load(std::memory_order::relaxed),
                                  points_[band][3].load(std::memory_order::relaxed),
                                  points_[band][4].load(std::memory_order::relaxed),
                                  points_[band][1].load(std::memory_order::relaxed),
                                  points_[band][2].load(std::memory_order::relaxed),
                                  to_update_side_y_flags_[band],
                                  side_points_[band][1].load(std::memory_order::relaxed),
                                  side_points_[band][2].load(std::memory_order::relaxed),
                                  ideal_[band].getFilterType() == zldsp::filter::kAllPass,
                                  ideal_[band].getOrder() == 1);
                to_update_base_y_flags_[band] = false;
                to_update_target_y_flags_[band] = false;
                to_update_side_y_flags_[band] = false;
                if (threadShouldExit()) {
                    break;
                }
            }
            for (size_t lr = 0; lr < 5; ++lr) {
                updateSum(lr);
                if (threadShouldExit()) {
                    break;
                }
            }
            if (update_dynamic_ons) {
                // show dynamics after publishing the target fill and handle position.
                displayed_dynamic_ons_.getWriter() = c_dynamic_ons_;
                displayed_dynamic_ons_.publish();
                message_to_update_panels_.signal();
            }
        }
    }

    void ResponsePanel::parameterChanged(const juce::String& parameter_ID, const float value) {
        if (parameter_ID.startsWith(zlp::PGainScale::kID)) {
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                empty_[band].setGain(
                    std::clamp(
                        original_base_gains_[band].load(std::memory_order::relaxed) * value / 100.f, -30.f, 30.f));
                to_update_empty_flags_[band].signal();
                target_gains_[band].store(
                    std::clamp(
                        original_target_gains_[band].load(std::memory_order::relaxed) * value / 100.f, -30.f, 30.f),
                    std::memory_order::relaxed);
                to_update_target_gain_flags_[band].signal();
            }
            return;
        }
        const auto band = static_cast<size_t>(parameter_ID.getTrailingIntValue());
        if (parameter_ID.startsWith(zlp::PFilterStatus::kID)) {
            filter_status_[band].store(static_cast<zlp::FilterStatus>(std::round(value)), std::memory_order::relaxed);
            to_update_filter_status_.signal();
        } else if (parameter_ID.startsWith(zlp::PLRMode::kID)) {
            lr_modes_[band].store(static_cast<int>(std::round(value)), std::memory_order::relaxed);
            to_update_lr_modes_.signal();
        } else if (parameter_ID.startsWith(zlp::PFilterType::kID)) {
            empty_[band].setFilterType(static_cast<zldsp::filter::FilterType>(std::round(value)));
            to_update_empty_flags_[band].signal();
            to_update_dynamic_ons_.signal();
        } else if (parameter_ID.startsWith(zlp::POrder::kID)) {
            empty_[band].setOrder(zlp::POrder::kOrderArray[static_cast<size_t>(std::round(value))]);
            to_update_empty_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PFreq::kID)) {
            empty_[band].setFreq(value);
            to_update_empty_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PGain::kID)) {
            original_base_gains_[band].store(value, std::memory_order::relaxed);
            empty_[band].setGain(
                std::clamp(value * gain_scale_.load(std::memory_order::relaxed) / 100.f, -30.f, 30.f));
            to_update_empty_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PQ::kID)) {
            empty_[band].setQ(value);
            to_update_empty_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PPassScaleON::kID)) {
            pass_scale_ons_[band].store(value > .5f, std::memory_order::relaxed);
            to_update_empty_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PPassScaleV::kID)) {
            pass_scales_[band].store(static_cast<double>(value) / 100.0, std::memory_order::relaxed);
            to_update_empty_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PDynamicON::kID)) {
            dynamic_ons_[band].store(value > .5f, std::memory_order::relaxed);
            to_update_dynamic_ons_.signal();
        } else if (parameter_ID.startsWith(zlp::PTargetGain::kID)) {
            original_target_gains_[band].store(value, std::memory_order::relaxed);
            target_gains_[band].store(
                std::clamp(value * gain_scale_.load(std::memory_order::relaxed) / 100.f, -30.f, 30.f),
                std::memory_order::relaxed);
            to_update_target_gain_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PSideFilterType::kID)) {
            if (value < .5f) {
                side_empty_[band].setFilterType(zldsp::filter::kBandPass);
            } else if (value < 1.5f) {
                side_empty_[band].setFilterType(zldsp::filter::kLowPass);
            } else if (value < 2.5f) {
                side_empty_[band].setFilterType(zldsp::filter::kHighPass);
            } else {
                side_empty_[band].setFilterType(zldsp::filter::kFlatGain);
            }
            to_update_side_empty_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PSideOrder::kID)) {
            side_empty_[band].setOrder(zlp::POrder::kOrderArray[static_cast<size_t>(std::round(value))]);
            to_update_side_empty_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PSideFreq::kID)) {
            side_empty_[band].setFreq(value);
            to_update_side_empty_flags_[band].signal();
        } else if (parameter_ID.startsWith(zlp::PSideQ::kID)) {
            side_empty_[band].setQ(value);
            to_update_side_empty_flags_[band].signal();
        }
    }

    bool ResponsePanel::isDynamicActive(const size_t band) const {
        return dynamic_ons_[band].load(std::memory_order::relaxed)
            && band_helper::isGainFilterType(empty_[band].getFilterType());
    }

    void ResponsePanel::updateCurveParas(const bool update_dynamic_ons) {
        // update filter status
        if (to_update_filter_status_.check()) {
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                const auto new_filter_status = filter_status_[band].load(std::memory_order::relaxed);
                if (c_filter_status_[band] != new_filter_status) {
                    c_filter_status_[band] = new_filter_status;
                    to_update_base_y_flags_[band] = true;
                    to_update_lr_flags_[static_cast<size_t>(c_lr_modes_[band])] = true;
                }
            }
            to_update_lr_modes_.signal();
        }
        // update dynamic ons
        if (update_dynamic_ons) {
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                const auto dynamic_on = isDynamicActive(band);
                if (c_dynamic_ons_[band] != dynamic_on) {
                    c_dynamic_ons_[band] = dynamic_on;
                    to_update_target_y_flags_[band] = dynamic_on;
                    to_update_lr_flags_[static_cast<size_t>(c_lr_modes_[band])] = true;
                }
            }
        }
        // update lr modes for summing
        if (to_update_lr_modes_.check()) {
            const auto main_mono = main_mono_.load(std::memory_order_relaxed);
            for (auto& indices : on_lr_indices_) {
                indices.clear();
            }
            lr_filter_status_.fill(zlp::FilterStatus::kOff);
            for (size_t band = 0; band < zlp::kBandNum; ++band) {
                const auto lr_mode = main_mono ? zlp::kStereo : lr_modes_[band].load(std::memory_order::relaxed);
                const auto lr = static_cast<size_t>(lr_mode);
                if (lr_mode != c_lr_modes_[band]) {
                    to_update_lr_flags_[static_cast<size_t>(c_lr_modes_[band])] = true;
                    to_update_lr_flags_[lr] = true;
                    c_lr_modes_[band] = lr_mode;
                }
                lr_filter_status_[lr] = std::max(lr_filter_status_[lr], c_filter_status_[band]);
                if (c_filter_status_[band] == zlp::FilterStatus::kOn) {
                    on_lr_indices_[lr].emplace_back(band);
                }
            }
            message_to_update_panels_.signal();
        }
        // update sample rate
        if (const auto sample_rate = sample_rate_.load(std::memory_order::relaxed);
            std::abs(sample_rate - c_sample_rate_) > 1.0) {
            c_sample_rate_ = sample_rate;
            c_slider_max_ = freq_helper::getSliderMax(sample_rate);
            fft_max_ = freq_helper::getFFTMax(sample_rate);
            for (auto& f : ideal_) {
                f.prepare(sample_rate);
            }
            const auto max_log_value = std::log(fft_max_ * 0.1) / static_cast<double>(kFFTSizeOverWidth);
            const auto interval_log_value = max_log_value / static_cast<double>(kResponsePoints - 1);
            const auto freq_scale = 20.0 * std::numbers::pi / sample_rate;
            for (size_t i = 0; i < kResponsePoints; ++i) {
                ws_[i] = static_cast<float>(std::exp(interval_log_value * static_cast<double>(i)) * freq_scale);
            }
            std::fill(to_update_base_y_flags_.begin(), to_update_base_y_flags_.end(), true);
        }
        // update width & xs
        if (to_update_bound_.check()) {
            c_width_ = width_.load(std::memory_order::relaxed);
            c_height_ = height_.load(std::memory_order::relaxed);
            c_font_size_ = font_size_.load(std::memory_order::relaxed);
            if (c_width_ < 1.f || c_height_ < 1.f) {
                return;
            }
            const auto interval_x_value = c_width_ / static_cast<float>(kResponsePoints - 1);
            for (size_t i = 0; i < kResponsePoints; ++i) {
                xs_[i] = static_cast<float>(i) * interval_x_value;
            }
            c_eq_max_db_idx_ = -1.f;
        }
        // update maximum db
        if (const auto eq_max_db_idx = eq_max_db_idx_ref_.load(std::memory_order::relaxed);
            std::abs(eq_max_db_idx - c_eq_max_db_idx_) > .1f) {
            c_eq_max_db_idx_ = eq_max_db_idx;
            const auto z = base_.getCurveDBScale(static_cast<size_t>(std::round(eq_max_db_idx)));
            const auto h = c_height_ - static_cast<float>(getBottomAreaHeight(c_font_size_));
            const auto padding = c_font_size_ * kDraggerScale;
            const auto h1 = h * .5f;
            const auto h2 = h - padding;
            c_k_ = (h1 - h2) / z;
            c_b_ = h1;
            std::fill(to_update_base_y_flags_.begin(), to_update_base_y_flags_.end(), true);
            to_update_lr_flags_.fill(true);
        }
        // mark affected curves and static sums
        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            const auto empty_changed = to_update_empty_flags_[band].check();
            const auto target_gain_changed = to_update_target_gain_flags_[band].check();
            const auto side_changed = to_update_side_empty_flags_[band].check();
            to_update_base_y_flags_[band] = to_update_base_y_flags_[band] || empty_changed;
            to_update_target_y_flags_[band] = c_dynamic_ons_[band] &&
                (to_update_target_y_flags_[band] || to_update_base_y_flags_[band] || target_gain_changed);
            to_update_side_y_flags_[band] = to_update_base_y_flags_[band] || side_changed;
            if (to_update_base_y_flags_[band] && !c_dynamic_ons_[band]
                && c_filter_status_[band] == zlp::FilterStatus::kOn) {
                to_update_lr_flags_[static_cast<size_t>(c_lr_modes_[band])] = true;
            }
        }
    }

    bool ResponsePanel::updateCurveMags() {
        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            if (c_filter_status_[band] != zlp::FilterStatus::kOff) {
                if (to_update_base_y_flags_[band]) {
                    auto para = empty_[band].getParas();
                    para.freq = std::min(para.freq, c_slider_max_);
                    if (pass_scale_ons_[band].load(std::memory_order::relaxed)) {
                        if (para.filter_type == zldsp::filter::kLowPass) {
                            para.filter_type = zldsp::filter::kScaledLowPass;
                        } else if (para.filter_type == zldsp::filter::kHighPass) {
                            para.filter_type = zldsp::filter::kScaledHighPass;
                        }
                    }
                    ideal_[band].setScale(pass_scales_[band].load(std::memory_order::relaxed));
                    ideal_[band].forceUpdate(para);
                    ideal_[band].updateMagnitudeSquare(ws_, base_mags_[band]);
                    zldsp::vector::sqr_mag_to_db(base_mags_[band].data(), base_mags_[band].size());
                    const auto center_w = para.freq * (2.0 * std::numbers::pi / c_sample_rate_);
                    const float center_square_magnitude = zldsp::chore::squareGainToDecibels(
                        ideal_[band].getCenterMagnitudeSquare(static_cast<float>(center_w)));
                    const auto [left_x, center_x, right_x] = getLeftCenterRightX(para);

                    points_[band][0].store(static_cast<float>(center_x), std::memory_order::relaxed);
                    points_[band][1].store(static_cast<float>(left_x), std::memory_order::relaxed);
                    points_[band][2].store(static_cast<float>(right_x), std::memory_order::relaxed);
                    points_[band][3].store(c_k_ * center_square_magnitude + c_b_, std::memory_order::relaxed);
                    para.gain = original_base_gains_[band].load(std::memory_order::relaxed);
                    points_[band][4].store(c_k_ * getButtonMag(para) + c_b_, std::memory_order::relaxed);

                    if (threadShouldExit()) {
                        return false;
                    }
                    message_to_update_draggers_[band].signal();
                    message_to_update_draggers_total_.signal();
                }
                if (to_update_target_y_flags_[band]) {
                    const auto target_gain = target_gains_[band].load(std::memory_order::relaxed);
                    ideal_[band].setGain(target_gain);
                    ideal_[band].updateCoeffs();
                    ideal_[band].updateMagnitudeSquare(ws_, target_mags_[band]);
                    zldsp::vector::sqr_mag_to_db(target_mags_[band].data(), target_mags_[band].size());
                    auto para = ideal_[band].getParas();
                    para.gain = original_target_gains_[band].load(std::memory_order::relaxed);
                    points_[band][5].store(c_k_ * getButtonMag(para) + c_b_, std::memory_order::relaxed);

                    if (threadShouldExit()) {
                        return false;
                    }
                    message_to_update_target_dragger_.signal();
                    message_to_update_draggers_total_.signal();
                }
                if (to_update_side_y_flags_[band]) {
                    auto para = side_empty_[band].getParas();
                    para.freq = std::min(para.freq, c_slider_max_);
                    const auto [left_x, center_x, right_x] = getLeftCenterRightX(para);
                    side_points_[band][0].store(center_x, std::memory_order::relaxed);
                    if (para.filter_type == zldsp::filter::kLowPass) {
                        side_points_[band][1].store(0.f, std::memory_order::relaxed);
                        side_points_[band][2].store(center_x, std::memory_order::relaxed);
                    } else if (para.filter_type == zldsp::filter::kHighPass) {
                        side_points_[band][1].store(center_x, std::memory_order::relaxed);
                        side_points_[band][2].store(c_width_, std::memory_order::relaxed);
                    } else {
                        side_points_[band][1].store(left_x, std::memory_order::relaxed);
                        side_points_[band][2].store(right_x, std::memory_order::relaxed);
                    }
                    message_to_update_side_dragger_.signal();
                    message_to_update_draggers_total_.signal();
                }
            } else if (to_update_base_y_flags_[band]) {
                points_[band][4].store(-10000.f, std::memory_order::relaxed);
            }
        }
        return true;
    }

    void ResponsePanel::updateSum(const size_t lr) {
        auto& static_db = static_sum_dbs_[lr];
        if (to_update_lr_flags_[lr] && lr_filter_status_[lr] == zlp::FilterStatus::kOn) {
            static_db.fill(0.f);
        }

        size_t dynamic_count = 0;
        for (const auto band : on_lr_indices_[lr]) {
            if (c_dynamic_ons_[band]) {
                auto& filter = ideal_[band];
                filter.setGain(p_ref_.getController().getCurrentGain(band));
                filter.updateCoeffs();
                filter.updateMagnitudeSquare(ws_, dynamic_powers_[dynamic_count++]);
                if (threadShouldExit()) {
                    return;
                }
            } else if (to_update_lr_flags_[lr]) {
                zldsp::vector::add(static_db.data(), base_mags_[band].data(), kResponsePoints);
            }
        }
        if (to_update_lr_flags_[lr] || dynamic_count != 0) {
            sum_panel_.run(lr, lr_filter_status_[lr], xs_, c_k_, c_b_, static_db,
                           std::span(dynamic_powers_).first(dynamic_count));
            to_update_lr_flags_[lr] = false;
        }
    }

    float ResponsePanel::getButtonMag(const zldsp::filter::FilterParameters& para) {
        if (para.filter_type == zldsp::filter::kPeak
            || para.filter_type == zldsp::filter::kFlatGain) {
            return static_cast<float>(para.gain);
        } else if (para.filter_type == zldsp::filter::kLowShelf
            || para.filter_type == zldsp::filter::kHighShelf
            || para.filter_type == zldsp::filter::kTiltShelf
            || para.filter_type == zldsp::filter::kFlatTilt) {
            return static_cast<float>(0.5 * para.gain);
        } else {
            return 0.f;
        }
    }

    std::tuple<float, float, float> ResponsePanel::getLeftCenterRightX(zldsp::filter::FilterParameters para) const {
        const auto freq_to_x_scale = 1.0 / std::log(
            fft_max_ * 0.1) * static_cast<double>(c_width_) * static_cast<double>(
            kFFTSizeOverWidth);
        const auto center_x = std::log(para.freq / 10.0) * freq_to_x_scale;

        switch (para.filter_type) {
        case zldsp::filter::kPeak:
        case zldsp::filter::kBandPass:
        case zldsp::filter::kNotch:
        default: {
            const auto bandwidth = para.freq / para.q;
            const auto left_f = 0.5 * bandwidth * (std::sqrt(4.0 * para.q * para.q + 1.0) - 1.0);
            const auto left_x = std::log(left_f / 10.0) * freq_to_x_scale;
            const auto right_f = left_f + bandwidth;
            const auto right_x = std::log(right_f / 10.0) * freq_to_x_scale;
            return std::make_tuple(static_cast<float>(left_x),
                                   static_cast<float>(center_x),
                                   static_cast<float>(right_x));
        }
        case zldsp::filter::kAllPass: {
            if (para.order == 1) {
                para.q = std::sqrt(2) * 0.5;
            }
            para.order = 2;
            const auto bandwidth = para.freq / para.q;
            const auto left_f = 0.5 * bandwidth * (std::sqrt(4.0 * para.q * para.q + 1.0) - 1.0);
            const auto left_x = std::log(left_f / 10.0) * freq_to_x_scale;
            const auto right_f = left_f + bandwidth;
            const auto right_x = std::log(right_f / 10.0) * freq_to_x_scale;
            return std::make_tuple(static_cast<float>(left_x),
                                   static_cast<float>(center_x),
                                   static_cast<float>(right_x));
        }
        case zldsp::filter::kTiltShelf:
        case zldsp::filter::kFlatTilt:
        case zldsp::filter::kFlatGain: {
            return std::make_tuple(0.f, static_cast<float>(center_x), c_width_);
        }
        case zldsp::filter::kLowShelf:
        case zldsp::filter::kScaledHighPass:
        case zldsp::filter::kHighPass: {
            return std::make_tuple(0.f, static_cast<float>(center_x), static_cast<float>(center_x));
        }
        case zldsp::filter::kHighShelf:
        case zldsp::filter::kScaledLowPass:
        case zldsp::filter::kLowPass: {
            return std::make_tuple(static_cast<float>(center_x), static_cast<float>(center_x), c_width_);
        }
        }
    }

    void ResponsePanel::turnMatchON(const bool match_on) {
        dragger_panel_.setVisible(!match_on);
    }
}
