// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "zlp_definitions.hpp"
#include "juce_helper/parameter.hpp"

namespace zlp {
    namespace {
        using Group = juce::AudioProcessorParameterGroup;

        template <class... Parameters>
        auto makeGlobalGroup() {
            return std::make_unique<Group>("global", "Global", " / ",
                                           juce_helper::globalParameter<Parameters>()...);
        }

        template <class... Parameters>
        auto makeBandGroup(const size_t index) {
            const juce_helper::IndexedParameters<kBandNum> parameters{index};
            const auto suffix = juce::String(index);
            return std::make_unique<Group>("band" + suffix, "Band " + suffix, " / ",
                                           parameters.make<Parameters>()...);
        }
    }

    juce::AudioProcessorValueTreeState::ParameterLayout getParameterLayout() {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        layout.add(makeGlobalGroup<
            PFilterStructure, PExtSide, PBypass, POutputGain, PGainScale,
            PAutoGain, PStaticGain, PPhaseFlip, PLookahead, POutputStereo>());

        for (size_t i = 0; i < kBandNum; ++i) {
            layout.add(makeBandGroup<
                PFilterStatus, PFilterType, POrder, PLRMode, PFreq, PGain, PTargetGain, PQ,
                PDynamicON, PDynamicBypass, PThresholdReference, PThresholdMode,
                PAbsoluteThreshold, PRelativeThreshold, PAutoThresholdOffset,
                PKneeW, PAutoKneeScale, PAttack, PRelease,
                PSideLRMode, PSideLink, PDynamicRMSLength, PDynamicRMSMix, PDynamicSmooth,
                PSideFilterType, PSideOrder, PSideFreq, PSideQ,
                PPassScaleON, PPassScaleV>(i));
        }
        return layout;
    }
}
