// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "side_loudness_display_panel.hpp"

#include "../../gui/slider/compact_linear_slider/compact_linear_slider.hpp"

namespace zlpanel {
    SideLoudnessDisplayPanel::SideLoudnessDisplayPanel(PluginProcessor& p, zlgui::UIState& base) :
        p_ref_(p), base_(base) {
        setInterceptsMouseClicks(false, false);
    }

    void SideLoudnessDisplayPanel::paint(juce::Graphics& g) {
        const auto clipped_loudness = zlp::PThreshold::kRange.getRange().clipValue(loudness_);
        const auto loudness_p = zlp::PThreshold::convertTo01(clipped_loudness);
        if (!meter_mask_.isEmpty()) {
            g.reduceClipRegion(meter_mask_);
        }
        g.setGradientFill(gradient_);
        g.fillRect(meter_bound_.withWidth(meter_bound_.getWidth() * loudness_p));
    }

    void SideLoudnessDisplayPanel::resized() {
        lookAndFeelChanged();
    }

    void SideLoudnessDisplayPanel::updateBand() {
        if (base_.getSelectedBand() < zlp::kBandNum) {
            const auto band_s = std::to_string(base_.getSelectedBand());
            dynamic_on_ = p_ref_.parameters_.getRawParameterValue(zlp::PDynamicON::kID + band_s);
            dynamic_learn_on_ = p_ref_.parameters_.getRawParameterValue(zlp::PDynamicLearn::kID + band_s);
        } else {
            dynamic_on_ = nullptr;
            dynamic_learn_on_ = nullptr;
        }
    }

    void SideLoudnessDisplayPanel::repaintCallBack() {
        if (const auto band = base_.getSelectedBand(); band < zlp::kBandNum && isVisible()) {
            loudness_ = static_cast<float>(p_ref_.getController().getSideLoudness(band));
        }
    }

    void SideLoudnessDisplayPanel::repaintCallBackSlow() {
        if (dynamic_on_ != nullptr) {
            if (dynamic_on_->load(std::memory_order::relaxed) > .5f
                && dynamic_learn_on_->load(std::memory_order::relaxed) < .5f) {
                setVisible(true);
            } else {
                setVisible(false);
            }
        } else {
            setVisible(false);
        }
    }

    void SideLoudnessDisplayPanel::lookAndFeelChanged() {
        auto bound = getLocalBounds();
        meter_mask_.clear();
        if (base_.gui.getUIStyle() == zlgui::UIStyle::kFlat) {
            const auto track = zlgui::slider::CompactLinearSlider<>::getFlatTrackBounds(
                bound, base_.gui.getFontSize());
            meter_bound_ = track.translated(0, -track.getHeight()).toFloat();
            meter_mask_.addRoundedRectangle(meter_bound_, meter_bound_.getHeight() * .5f);
        } else {
            meter_bound_ = bound.removeFromBottom(bound.getHeight() / 4).toFloat();
        }

        gradient_.clearColours();
        gradient_.point1 = {meter_bound_.getX(), 0.f};
        gradient_.point2 = {meter_bound_.getRight(), 0.f};
        const auto colour = base_.gui.getColourBlendedWithBackground(base_.gui.getTextColour(), .5f);
        gradient_.addColour(0.f, colour.withAlpha(0.f));
        gradient_.addColour(.1f, colour);
        gradient_.addColour(1.f, colour);
    }
}
