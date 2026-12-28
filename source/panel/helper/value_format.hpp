// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../../gui/interface_definitions.hpp"
#include "../../gui/slider/value_to_text/value_to_text.hpp"

namespace zlpanel::value_format {
    using zlgui::ValueToText;
    using Kilo = ValueToText::KiloMode;

    /**
     * normal and compact numeric formats with an optional visual suffix
     */
    struct ValueFormat {
        ValueToText normal, compact;
        const char* suffix = nullptr;

        /** @return the numeric formatter for the selected style */
        [[nodiscard]] const ValueToText& get(const zlgui::ValueStyle style) const noexcept {
            return style == zlgui::ValueStyle::kNormal ? normal : compact;
        }

        /** apply the selected style and refresh the slider's cached text */
        template <typename Slider>
        void applyTo(Slider& slider, const zlgui::ValueStyle style) const {
            if (suffix != nullptr) {
                slider.value_formatter_ = [format = get(style), unit = suffix](const double value) {
                    return format(value) + unit;
                };
            } else {
                slider.value_formatter_ = nullptr;
                slider.setValueToText(get(style));
            }
            slider.visibilityChanged();
        }
    };

    // decimals for values below 10, 100, 1k, 10k, 100k and above
    inline const ValueToText kFull{Kilo::k10K, {3, 2, 1, 0, 1, 0}};
    inline const ValueToText kMedium{Kilo::k10K, {2, 2, 1, 0, 1, 0}};
    inline const ValueToText kShort{Kilo::k10K, {2, 1, 0, 0, 1, 0}};
    inline const ValueToText kLevel{Kilo::k10K, {1, 1, 0, 0, 1, 0}};
    inline const ValueToText kSide{Kilo::k1K, {2, 1, 0, 1, 0, 0}};

    inline const ValueFormat kDefault{kFull, kFull};

    // band
    inline const ValueFormat kFrequency{kFull, kShort};
    inline const ValueFormat kGain{kMedium, kLevel};
    inline const ValueFormat kPassScale{kFull, kShort};
    inline const ValueFormat kQ{kFull, kShort};

    // dynamics
    inline const ValueFormat kAbsoluteThreshold{kMedium, kLevel};
    inline const ValueFormat kRelativeThreshold{kMedium, kLevel};
    inline const ValueFormat kThresholdOffset{kMedium, kLevel};
    inline const ValueFormat kKneeWidth{kMedium, kLevel};
    inline const ValueFormat kKneeScale{kFull, kFull, "%"};
    inline const ValueFormat kAttack{kMedium, kShort};
    inline const ValueFormat kRelease{kMedium, kShort};
    inline const ValueFormat kSideFrequency{kSide, kSide};
    inline const ValueFormat kSideQ{kSide, kSide};
    inline const auto& kRmsLength = kDefault;
    inline const auto& kRmsMix = kDefault;
    inline const auto& kDynamicSmooth = kDefault;

    // output and analyzer
    inline const ValueFormat kOutputGain{kMedium, kLevel};
    inline const auto& kGainScale = kDefault;
    inline const auto& kLookahead = kDefault;
    inline const auto& kCollisionStrength = kDefault;

    // eq match
    inline const auto& kMatchShift = kDefault;
    inline const auto& kMatchScale = kDefault;
    inline const auto& kMatchTilt = kDefault;
    inline const auto& kMatchNumBands = kDefault;
}
