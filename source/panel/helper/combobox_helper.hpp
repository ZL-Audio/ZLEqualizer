// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "BinaryData.h"
#include "../../gui/combobox/compact_combobox/compact_combobox.hpp"
#include "../../state/state_definitions.hpp"

namespace zlpanel::combobox_helper {
    inline void setMono(zlgui::combobox::CompactCombobox& box, juce::DrawableComponent& icon, const bool mono) {
        if (mono) {
            box.getBox().hidePopup();
            box.getLAF().setBoxAlpha(0.f);
        }
        box.setVisible(!mono);
        icon.setVisible(mono);
    }

    [[nodiscard]] inline std::vector<std::unique_ptr<juce::Drawable>> makeStereoIcons() {
        std::vector<std::unique_ptr<juce::Drawable>> icons;
        icons.emplace_back(
            juce::Drawable::createFromImageData(BinaryData::stereo_svg, BinaryData::stereo_svgSize));
        icons.emplace_back(
            juce::Drawable::createFromImageData(BinaryData::left_svg, BinaryData::left_svgSize));
        icons.emplace_back(
            juce::Drawable::createFromImageData(BinaryData::right_svg, BinaryData::right_svgSize));
        icons.emplace_back(
            juce::Drawable::createFromImageData(BinaryData::mid_svg, BinaryData::mid_svgSize));
        icons.emplace_back(
            juce::Drawable::createFromImageData(BinaryData::side_svg, BinaryData::side_svgSize));
        return icons;
    }

    inline void setupBandStereoBox(zlgui::combobox::CompactCombobox& box) {
        box.setScrollEnabled(true);
        box.getLAF().setOption(juce::PopupMenu::Options()
            .withPreferredPopupDirection(juce::PopupMenu::Options::PopupDirection::upwards)
            .withMinimumNumColumns(box.getBox().getNumItems()));
    }

    [[nodiscard]] inline constexpr zlgui::combobox::Alignment getAlignment(const std::size_t alignment) noexcept {
        switch (alignment) {
        case zlstate::PComboboxAlignment::kLeft:
            return zlgui::combobox::Alignment::kLeft;
        case zlstate::PComboboxAlignment::kRight:
            return zlgui::combobox::Alignment::kRight;
        case zlstate::PComboboxAlignment::kCenter:
        default:
            return zlgui::combobox::Alignment::kCenter;
        }
    }

    [[nodiscard]] inline constexpr zlgui::combobox::Alignment getPaddedAlignment(const std::size_t alignment) noexcept {
        switch (alignment) {
        case zlstate::PComboboxAlignment::kLeft:
            return zlgui::combobox::Alignment::kLeftPadding;
        case zlstate::PComboboxAlignment::kRight:
            return zlgui::combobox::Alignment::kRightPadding;
        case zlstate::PComboboxAlignment::kCenter:
        default:
            return zlgui::combobox::Alignment::kCenter;
        }
    }
}
