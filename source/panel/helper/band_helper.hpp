// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <array>
#include <cmath>

#include "../../PluginProcessor.hpp"
#include "juce_parameter_value.hpp"

namespace zlpanel::band_helper {
    inline constexpr std::array kBandTransferParamIDs{
        zlp::PFilterStatus::kID,
        zlp::PFilterType::kID,
        zlp::POrder::kID,
        zlp::PLRMode::kID,
        zlp::PFreq::kID,
        zlp::PGain::kID,
        zlp::PTargetGain::kID,
        zlp::PQ::kID,
        zlp::PPassScaleON::kID,
        zlp::PPassScaleV::kID,
        zlp::PDynamicON::kID,
        zlp::PDynamicLearn::kID,
        zlp::PDynamicBypass::kID,
        zlp::PDynamicRelative::kID,
        zlp::PSideSwap::kID,
        zlp::PSideLink::kID,
        zlp::PThreshold::kID,
        zlp::PKneeW::kID,
        zlp::PAttack::kID,
        zlp::PRelease::kID,
        zlp::PDynamicRMSLength::kID,
        zlp::PDynamicRMSMix::kID,
        zlp::PDynamicSmooth::kID,
        zlp::PSideFilterType::kID,
        zlp::PSideOrder::kID,
        zlp::PSideFreq::kID,
        zlp::PSideQ::kID
    };

    inline zldsp::filter::FilterType getInitialFilterType(const float frequency, const float gain_portion = 0.f) {
        if (frequency < 20.f && std::abs(gain_portion) < .2f) {
            return zldsp::filter::FilterType::kHighPass;
        }
        if (frequency > 10000.f && std::abs(gain_portion) < .2f) {
            return zldsp::filter::FilterType::kLowPass;
        }
        if (frequency < 40.f) {
            return zldsp::filter::FilterType::kLowShelf;
        }
        if (frequency > 6250.f) {
            return zldsp::filter::FilterType::kHighShelf;
        }
        return zldsp::filter::FilterType::kPeak;
    }

    inline size_t findOffBand(PluginProcessor& p) {
        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            if (getValue(p.parameters_, zlp::PFilterStatus::kID + std::to_string(band)) < .1f) {
                return band;
            }
        }
        return zlp::kBandNum;
    }

    template <bool is_right = true>
    inline size_t findClosestBand(PluginProcessor& p, const size_t c_band) {
        if (c_band >= zlp::kBandNum) {
            return zlp::kBandNum;
        }

        const auto c_freq = getValue(p.parameters_, zlp::PFreq::kID + std::to_string(c_band));

        float closest_freq = is_right ? zlp::PFreq::kRange.end + 1.f : zlp::PFreq::kRange.start - 1.f;
        std::optional<size_t> closest_freq_index;

        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            // current band, ignore
            if (band == c_band) {
                continue;
            }
            // off band, ignore
            if (getValue(p.parameters_, zlp::PFilterStatus::kID + std::to_string(band)) < .5f) {
                continue;
            }

            const auto freq = getValue(p.parameters_, zlp::PFreq::kID + std::to_string(band));
            if constexpr (is_right) {
                if (freq >= c_freq) {
                    // find closest higher freq
                    if (freq < closest_freq) {
                        closest_freq = freq;
                        closest_freq_index = band;
                    }
                }
            } else {
                if (freq <= c_freq) {
                    // find closest lower freq
                    if (freq > closest_freq) {
                        closest_freq = freq;
                        closest_freq_index = band;
                    }
                }
            }
        }

        if (closest_freq_index) {
            return closest_freq_index.value();
        } else {
            return zlp::kBandNum;
        }
    }

    inline void turnOffBand(PluginProcessor& p, const size_t band) {
        const auto band_s = std::to_string(band);
        updateValue(p.parameters_.getParameter(zlp::PPassScaleON::kID + band_s), 0.f);
        updateValue(p.parameters_.getParameter(zlp::PPassScaleV::kID + band_s), 1.f);
        updateValue(p.parameters_.getParameter(zlp::PFilterStatus::kID + band_s), 0.f);
    }

    inline void turnOffBand(PluginProcessor& p, const size_t band, juce::SelectedItemSet<size_t>& items_set) {
        if (items_set.isSelected(band)) {
            const auto band_array = items_set.getItemArray();
            for (const size_t& b : band_array) {
                turnOffBand(p, b);
            }
            items_set.deselectAll();
        } else {
            turnOffBand(p, band);
        }
    }

    inline void applyBandFromValueTree(PluginProcessor& p, const size_t band, const juce::ValueTree& filter) {
        const auto band_s = std::to_string(band);
        for (const auto& para_id : kBandTransferParamIDs) {
            auto* para = p.parameters_.getParameter(para_id + band_s);
            if (para == nullptr) {
                continue;
            }
            if (filter.hasProperty(para_id)) {
                updateValue(para, para->getValueForText(filter.getProperty(para_id)));
            } else {
                updateValue(para, para->getDefaultValue());
            }
        }
    }

    inline void turnOnOffDynamic(PluginProcessor& p, const size_t c_band, const bool dynamic_on,
                                 const float eq_max_db) {
        const auto band_s = std::to_string(c_band);

        if (dynamic_on) {
            const auto gain = getValue(p.parameters_, zlp::PGain::kID + band_s);
            auto* target_gain_para = p.parameters_.getParameter(zlp::PTargetGain::kID + band_s);
            updateValue(target_gain_para,
                        target_gain_para->convertTo0to1(
                            gain >= -eq_max_db * 0.1f ? gain - eq_max_db * .3333f : gain + eq_max_db * .3333f));
        }

        updateValue(p.parameters_.getParameter(zlp::PDynamicBypass::kID + band_s),
                    dynamic_on ? 0.f : 1.f);

        updateValue(p.parameters_.getParameter(zlp::PDynamicLearn::kID + band_s),
                    dynamic_on ? 1.f : 0.f);

        updateValue(p.parameters_.getParameter(zlp::PSideLink::kID + band_s),
                    dynamic_on ? 1.f : 0.f);

        if (!dynamic_on) {
            for (const auto& ID : {zlp::PThreshold::kID, zlp::PKneeW::kID, zlp::PAttack::kID, zlp::PRelease::kID,
                                   zlp::PDynamicRMSLength::kID, zlp::PDynamicRMSMix::kID, zlp::PDynamicSmooth::kID}) {
                auto* para = p.parameters_.getParameter(ID + band_s);
                updateValue(para, para->getDefaultValue());
            }
        }
    }
}
