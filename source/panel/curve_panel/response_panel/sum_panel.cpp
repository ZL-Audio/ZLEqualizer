// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "sum_panel.hpp"

namespace zlpanel {
    SumPanel::SumPanel(PluginProcessor& p, zlgui::UIState& base) :
        p_ref_(p), base_(base) {
        juce::ignoreUnused(p_ref_);
        setInterceptsMouseClicks(false, false);
    }

    void SumPanel::paintSameStereo(juce::Graphics& g) {
        for (size_t lr = 0; lr < 5; ++lr) {
            const auto i = static_cast<size_t>(4) - lr;
            paths_[i].pull();
            auto& path{paths_[i].getReader()};
            if (!path.isEmpty() && is_same_stereo_[i]) {
                g.setColour(base_.gui.getColourMap2(i));
                g.strokePath(path, juce::PathStrokeType(curve_thickness_,
                                                        juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::butt));
            }
        }
    }

    void SumPanel::paintDifferentStereo(juce::Graphics& g) {
        for (size_t lr = 0; lr < 5; ++lr) {
            const auto i = static_cast<size_t>(4) - lr;
            paths_[i].pull();
            auto& path{paths_[i].getReader()};
            if (!path.isEmpty() && !is_same_stereo_[i]) {
                g.setColour(base_.gui.getColourMap2(i).withAlpha(kDiffStereoAlphaMultiplier));
                g.strokePath(path, juce::PathStrokeType(curve_thickness_,
                                                        juce::PathStrokeType::curved,
                                                        juce::PathStrokeType::butt));
            }
        }
    }

    void SumPanel::resized() {
        lookAndFeelChanged();
    }

    void SumPanel::run(const size_t lr, const zlp::FilterStatus filter_status, const std::span<const float> xs,
                       const float k, const float b, const ResponseCurve& static_db,
                       const std::span<const ResponseCurve> dynamic_powers) {
        auto& path{paths_[lr].getWriter()};
        path.clear();
        if (filter_status == zlp::FilterStatus::kBypass) {
            path.startNewSubPath(xs.front(), b);
            path.lineTo(xs.back(), b);
        } else if (filter_status == zlp::FilterStatus::kOn) {
            if (dynamic_powers.empty()) {
                zldsp::vector::fma(temp_db_.data(), static_db.data(), k, b, temp_db_.size());
            } else {
                calculateSumDB(static_db, dynamic_powers, temp_db_);
                zldsp::vector::fma(temp_db_.data(), k, b, temp_db_.size());
            }
            PathMinimizer<1> minimizer(path);
            minimizer.drawPath(xs, temp_db_);
        }
        paths_[lr].publish();
    }

    void SumPanel::updateDrawingParas(const int lr, const bool is_same_stereo) {
        is_same_stereo_[static_cast<size_t>(lr)] = is_same_stereo;
    }

    void SumPanel::lookAndFeelChanged() {
        curve_thickness_ = base_.gui.getFontSize() * .275f * base_.getSumEQCurveThickness();
    }
}
