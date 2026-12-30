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
#include "../../helper/helper.hpp"
#include "../../multilingual/tooltip_helper.hpp"
#include "response_curve.hpp"

namespace zlpanel {
    class SumPanel final : public juce::Component {
    public:
        explicit SumPanel(PluginProcessor& p, zlgui::UIState& base);

        void paintSameStereo(juce::Graphics& g);

        void paintDifferentStereo(juce::Graphics& g);

        void resized() override;

        void updateDrawingParas(int lr, bool is_same_stereo);

        /**
         * publish the summed path for one channel group on the response thread
         * @param lr channel group index
         * @param filter_status on if any band is active, otherwise bypassed or off
         * @param xs horizontal position of each frequency in pixels
         * @param k vertical scale in pixels per decibel
         * @param b vertical position of unity gain in pixels
         * @param static_db cached sum of the static bands in decibels
         * @param dynamic_powers squared magnitudes of the active dynamic bands
         */
        void run(size_t lr, zlp::FilterStatus filter_status, std::span<const float> xs, float k, float b,
                 const ResponseCurve& static_db, std::span<const ResponseCurve> dynamic_powers);

    private:
        static constexpr float kDiffStereoAlphaMultiplier = .25f;

        PluginProcessor& p_ref_;
        zlgui::UIState& base_;

        std::array<TriBuffer<juce::Path>, 5> paths_{};

        std::array<bool, 5> is_same_stereo_{};

        float curve_thickness_{0.f};

        ResponseCurve temp_db_{};

        void lookAndFeelChanged() override;
    };
}
