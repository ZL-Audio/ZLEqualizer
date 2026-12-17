// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "controller.hpp"

namespace zlp {
    class FilterDynamicAttach final : private juce::AudioProcessorValueTreeState::Listener {
    public:
        explicit FilterDynamicAttach(juce::AudioProcessor& processor,
                                     juce::AudioProcessorValueTreeState& parameters,
                                     Controller& controller,
                                     size_t idx);

        ~FilterDynamicAttach() override;

    private:
        juce::AudioProcessorValueTreeState& parameters_;
        Controller& controller_;
        size_t idx_;

        static constexpr std::array kIDs{
            PDynamicON::kID, PDynamicBypass::kID,
            PThresholdMode::kID, PThresholdReference::kID,
            PSideLRMode::kID,
            PAbsoluteThreshold::kID, PRelativeThreshold::kID, PAutoThresholdOffset::kID,
            PKneeW::kID, PAutoKneeScale::kID, PAttack::kID, PRelease::kID,
            PDynamicRMSLength::kID, PDynamicRMSMix::kID, PDynamicSmooth::kID
        };

        void parameterChanged(const juce::String& parameter_ID, float value) override;
    };
}
