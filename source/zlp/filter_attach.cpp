// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "filter_attach.hpp"

namespace zlp {
    FilterAttach::FilterAttach(juce::AudioProcessor&,
                               juce::AudioProcessorValueTreeState& parameters,
                               Controller& controller, const size_t idx) :
        parameters_(parameters),
        controller_(controller),
        idx_(idx),
        empty_(controller.getEmptyFilters()[idx]),
        scale_(*parameters.getRawParameterValue(PGainScale::kID)),
        gain_(*parameters.getRawParameterValue(PGain::kID + std::to_string(idx))),
        update_flag_(controller.getEmptyUpdateFlags()[idx]),
        whole_update_flag_(controller.getUpdateFlag()),
        side_link_(*parameters.getRawParameterValue(PSideLink::kID + std::to_string(idx))),
        side_filter_type_updater_(parameters, PSideFilterType::kID + std::to_string(idx)),
        side_freq_updater_(parameters, PSideFreq::kID + std::to_string(idx)),
        side_Q_updater_(parameters, PSideQ::kID + std::to_string(idx)) {
        for (size_t i = 0; i < kIDs.size(); ++i) {
            const auto ID = kIDs[i] + std::to_string(idx_);
            parameters_.addParameterListener(ID, this);
            parameterChanged(ID, parameters.getRawParameterValue(ID)->load(std::memory_order::relaxed));
        }
        parameters_.addParameterListener(PGainScale::kID, this);
    }

    FilterAttach::~FilterAttach() {
        for (size_t i = 0; i < kIDs.size(); ++i) {
            parameters_.removeParameterListener(kIDs[i] + std::to_string(idx_), this);
        }
        parameters_.removeParameterListener(PGainScale::kID, this);
    }

    void FilterAttach::parameterChanged(const juce::String& parameter_ID, const float value) {
        if (parameter_ID.startsWith(PFilterStatus::kID)) {
            controller_.setFilterStatus(idx_, static_cast<FilterStatus>(std::round(value)));
        } else if (parameter_ID.startsWith(PFilterType::kID)) {
            empty_.setFilterType(static_cast<zldsp::filter::FilterType>(std::round(value)));
            update_flag_.signal();
            whole_update_flag_.signal();
            if (side_link_.load(std::memory_order::relaxed) > .5f) {
                updateLinkedSideFilter();
            }
        } else if (parameter_ID.startsWith(POrder::kID)) {
            empty_.setOrder(POrder::kOrderArray[static_cast<size_t>(std::round(value))]);
            update_flag_.signal();
            whole_update_flag_.signal();
        } else if (parameter_ID.startsWith(PLRMode::kID)) {
            controller_.setLRMS(idx_, static_cast<FilterStereo>(std::round(value)));
        } else if (parameter_ID.startsWith(PFreq::kID)) {
            empty_.setFreq(value);
            update_flag_.signal();
            whole_update_flag_.signal();
            if (side_link_.load(std::memory_order::relaxed) > .5f) {
                updateSideFreq();
            }
        } else if (parameter_ID.startsWith(PGain::kID)) {
            empty_.setGain(std::clamp(value * (scale_.load(std::memory_order::relaxed) / 100.f), -30.f, 30.f));
            update_flag_.signal();
            whole_update_flag_.signal();
        } else if (parameter_ID.startsWith(PQ::kID)) {
            empty_.setQ(value);
            update_flag_.signal();
            whole_update_flag_.signal();
            if (side_link_.load(std::memory_order::relaxed) > .5f) {
                updateSideQ();
            }
        } else if (parameter_ID.startsWith(PPassScaleON::kID)) {
            controller_.setPassScaleON(idx_, value > .5f);
        } else if (parameter_ID.startsWith(PPassScaleV::kID)) {
            controller_.setScale(idx_, static_cast<double>(value) / 100.0);
        } else if (parameter_ID.startsWith(PSideLink::kID)) {
            if (value > .5f) {
                updateLinkedSideFilter();
            }
        } else if (parameter_ID.startsWith(PGainScale::kID)) {
            empty_.setGain(std::clamp(gain_.load(std::memory_order::relaxed) * (value / 100.f), -30.f, 30.f));
            update_flag_.signal();
            whole_update_flag_.signal();
        }
    }

    void FilterAttach::updateLinkedSideFilter() {
        updateSideFilterType();
        updateSideFreq();
        updateSideQ();
    }

    void FilterAttach::updateSideFilterType() {
        const auto filter_type = empty_.getFilterType();
        if (filter_type == zldsp::filter::kPeak) {
            side_filter_type_updater_.update(0.f);
        } else if (filter_type == zldsp::filter::kLowShelf) {
            side_filter_type_updater_.update(1.f);
        } else if (filter_type == zldsp::filter::kHighShelf) {
            side_filter_type_updater_.update(2.f);
        } else if (filter_type == zldsp::filter::kFlatGain
            || filter_type == zldsp::filter::kFlatTilt
            || filter_type == zldsp::filter::kTiltShelf) {
            side_filter_type_updater_.update(static_cast<float>(PSideFilterType::kAllI));
        }
    }

    void FilterAttach::updateSideFreq() {
        const auto filter_type = empty_.getFilterType();
        if (filter_type == zldsp::filter::kPeak
            || filter_type == zldsp::filter::kLowShelf
            || filter_type == zldsp::filter::kHighShelf
            || filter_type == zldsp::filter::kFlatGain
            || filter_type == zldsp::filter::kFlatTilt
            || filter_type == zldsp::filter::kTiltShelf) {
            const auto freq = static_cast<float>(empty_.getFreq());
            side_freq_updater_.update(freq);
        }
    }

    void FilterAttach::updateSideQ() {
        if (empty_.getFilterType() == zldsp::filter::kPeak) {
            const auto q = static_cast<float>(empty_.getQ());
            side_Q_updater_.update(q);
        }
    }
}
