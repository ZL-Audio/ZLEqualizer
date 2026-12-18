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
#include <atomic>
#include <cmath>
#include <optional>
#include <string_view>
#include <utility>

#include "../../PluginProcessor.hpp"
#include "../../state/ui_state.hpp"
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
        zlp::PThresholdMode::kID,
        zlp::PDynamicBypass::kID,
        zlp::PThresholdReference::kID,
        zlp::PSideLRMode::kID,
        zlp::PSideLink::kID,
        zlp::PAbsoluteThreshold::kID,
        zlp::PRelativeThreshold::kID,
        zlp::PAutoThresholdOffset::kID,
        zlp::PKneeW::kID,
        zlp::PAutoKneeScale::kID,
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

    inline bool isSlope6Disabled(const int ftype) {
        return ftype == zldsp::filter::kPeak || ftype == zldsp::filter::kBandPass || ftype == zldsp::filter::kNotch;
    }

    inline void updateSlopeBox(juce::ComboBox& box, const std::atomic<float>& slope, const bool slope_6_disabled) {
        // only adjust the fallback so a pending menu selection survives the refresh
        if (slope.load(std::memory_order::relaxed) < .5f) {
            if (slope_6_disabled && box.getSelectedId() == 1) {
                box.setSelectedId(2, juce::dontSendNotification);
            } else if (!slope_6_disabled && !box.isItemEnabled(1) && box.getSelectedId() == 2) {
                box.setSelectedId(1, juce::dontSendNotification);
            }
        }
        box.setItemEnabled(1, !slope_6_disabled);
    }

    inline bool isGainFilterType(const int ftype) {
        return ftype >= 0 && ftype <= zldsp::filter::kFlatGain
            && zldsp::filter::isGainFilter(static_cast<zldsp::filter::FilterType>(ftype));
    }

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

        // use the slot index to order bands at the same frequency
        using BandKey = std::pair<float, size_t>;
        const BandKey current{getValue(p.parameters_, zlp::PFreq::kID + std::to_string(c_band)), c_band};
        std::optional<BandKey> closest;

        for (size_t band = 0; band < zlp::kBandNum; ++band) {
            // current band, ignore
            if (band == c_band) {
                continue;
            }
            const auto suffix = std::to_string(band);
            // off band, ignore
            if (getValue(p.parameters_, zlp::PFilterStatus::kID + suffix) < .5f) {
                continue;
            }

            const BandKey candidate{getValue(p.parameters_, zlp::PFreq::kID + suffix), band};
            if constexpr (is_right) {
                if (candidate > current && (!closest || candidate < *closest)) {
                    closest = candidate;
                }
            } else if (candidate < current && (!closest || candidate > *closest)) {
                closest = candidate;
            }
        }

        return closest ? closest->second : zlp::kBandNum;
    }

    inline void turnOffBand(PluginProcessor& p, const size_t band) {
        const auto band_s = std::to_string(band);
        updateValue(p.parameters_.getParameter(zlp::PFilterStatus::kID + band_s), 0.f);
        updateValue(p.parameters_.getParameter(zlp::PPassScaleON::kID + band_s), 0.f);
        updateValue(p.parameters_.getParameter(zlp::PPassScaleV::kID + band_s), 1.f);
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

    inline size_t splitBand(PluginProcessor& p, const size_t source,
                            const zlp::FilterStereo stereo1, const zlp::FilterStereo stereo2) {
        if (p.getMonoInputs().main) {
            return zlp::kBandNum;
        }
        const auto destination = findOffBand(p);
        if (destination == zlp::kBandNum) {
            return destination;
        }

        const auto source_s = std::to_string(source);
        const auto destination_s = std::to_string(destination);
        for (const auto& id : kBandTransferParamIDs) {
            const std::string_view key{id};
            if (key == zlp::PFilterStatus::kID || key == zlp::PLRMode::kID) {
                continue;
            }
            const auto* from = p.parameters_.getParameter(id + source_s);
            updateValue(p.parameters_.getParameter(id + destination_s), from->getValue());
        }

        // keep the destination off until both bands are routed
        const auto* source_status = p.parameters_.getParameter(zlp::PFilterStatus::kID + source_s);
        auto* destination_status = p.parameters_.getParameter(zlp::PFilterStatus::kID + destination_s);
        const auto mode = static_cast<zlp::FilterStereo>(
            std::round(getValue(p.parameters_, zlp::PLRMode::kID + source_s)));
        const auto destination_mode = mode == stereo2 ? stereo1 : stereo2;
        updateValue(p.parameters_.getParameter(zlp::PLRMode::kID + destination_s),
                    zlp::PLRMode::convertTo01(destination_mode));
        if (mode != stereo1 && mode != stereo2) {
            updateValue(p.parameters_.getParameter(zlp::PLRMode::kID + source_s),
                        zlp::PLRMode::convertTo01(stereo1));
        }
        updateValue(destination_status, source_status->getValue());
        return destination;
    }

    inline void writeBandToValueTree(const PluginProcessor& p, const size_t band, juce::ValueTree& filter) {
        const auto band_s = std::to_string(band);
        for (const auto& id : kBandTransferParamIDs) {
            const auto* para = p.parameters_.getParameter(id + band_s);
            filter.setProperty(id, para->getCurrentValueAsText(), nullptr);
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

    inline void clearSideSolo(zlgui::UIState& base, const size_t band) {
        if (base.getSoloWholeIdx() == zlp::kBandNum + band) {
            base.setSoloWholeIdx(2 * zlp::kBandNum);
        }
    }

    inline void resetThresholds(PluginProcessor& p, const std::string& suffix) {
        for (const auto* id : {zlp::PThresholdReference::kID, zlp::PThresholdMode::kID,
                               zlp::PAbsoluteThreshold::kID, zlp::PRelativeThreshold::kID,
                               zlp::PAutoThresholdOffset::kID, zlp::PKneeW::kID, zlp::PAutoKneeScale::kID}) {
            auto* para = p.parameters_.getParameter(id + suffix);
            updateValue(para, para->getDefaultValue());
        }
    }

    inline void turnOnOffDynamic(PluginProcessor& p, zlgui::UIState& base, const size_t band,
                                 const bool dynamic_on, const float eq_max_db) {
        const auto band_s = std::to_string(band);
        auto* dynamic_para = p.parameters_.getParameter(zlp::PDynamicON::kID + band_s);

        if (dynamic_on) {
            const auto* main_mode = p.parameters_.getParameter(zlp::PLRMode::kID + band_s);
            updateValue(p.parameters_.getParameter(zlp::PSideLRMode::kID + band_s), main_mode->getValue());

            const auto gain = getValue(p.parameters_, zlp::PGain::kID + band_s);
            auto* target_gain_para = p.parameters_.getParameter(zlp::PTargetGain::kID + band_s);
            updateValue(target_gain_para,
                        target_gain_para->convertTo0to1(
                            gain >= -eq_max_db * 0.1f ? gain - eq_max_db * .3333f : gain + eq_max_db * .3333f));
        } else {
            updateValue(dynamic_para, 0.f);
            clearSideSolo(base, band);
            // clear the previous side mode when reusing a slot for a static band
            if (getValue(p.parameters_, zlp::PFilterStatus::kID + band_s) < .5f) {
                auto* side_mode = p.parameters_.getParameter(zlp::PSideLRMode::kID + band_s);
                updateValue(side_mode, side_mode->getDefaultValue());
            }
        }

        updateValue(p.parameters_.getParameter(zlp::PDynamicBypass::kID + band_s),
                    dynamic_on ? 0.f : 1.f);

        updateValue(p.parameters_.getParameter(zlp::PSideLink::kID + band_s),
                    dynamic_on ? 1.f : 0.f);

        if (dynamic_on) {
            // enable dynamics only after the linked side filter is ready
            updateValue(dynamic_para, 1.f);
        } else {
            resetThresholds(p, band_s);
            for (const auto& ID : {zlp::PAttack::kID, zlp::PRelease::kID,
                                   zlp::PDynamicRMSLength::kID, zlp::PDynamicRMSMix::kID, zlp::PDynamicSmooth::kID}) {
                auto* para = p.parameters_.getParameter(ID + band_s);
                updateValue(para, para->getDefaultValue());
            }
        }
    }

    inline void handleFilterTypeChange(PluginProcessor& p, zlgui::UIState& base, const size_t band,
                                       const int old_ftype, const int ftype) {
        const auto band_s = std::to_string(band);
        // keep settings that were already hidden before the edit
        if (!isSlope6Disabled(old_ftype) && isSlope6Disabled(ftype)
            && getValue(p.parameters_, zlp::POrder::kID + band_s) < .5f) {
            updateValue(p.parameters_.getParameter(zlp::POrder::kID + band_s), zlp::POrder::convertTo01(1));
        }
        if (!isGainFilterType(ftype)) {
            if (isGainFilterType(old_ftype) && getValue(p.parameters_, zlp::PDynamicON::kID + band_s) > .5f) {
                turnOnOffDynamic(p, base, band, false, 0.f);
            } else {
                clearSideSolo(base, band);
            }
        }
    }
}
