// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "match_legend_panel.hpp"

#include "../../helper/panel_constants.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace zlpanel {
    namespace {
        constexpr std::array<const char*, 3> kLegendNames{"Source", "Target", "Difference"};
        constexpr float kFontScale = 1.25f;
        constexpr float kRowHeightScale = 1.5f;
        constexpr float kSwatchWidthScale = 1.5f;
    }

    MatchLegendPanel::MatchLegendPanel(zlgui::UIState& base) :
        base_(base) {
        setInterceptsMouseClicks(false, false);
        setBufferedToImage(true);
    }

    int MatchLegendPanel::getIdealWidth() const {
        const auto font_size = base_.gui.getFontSize();
        if (font_size <= 0.f) {
            return 0;
        }
        const auto padding = getPaddingSize(font_size);
        const auto swatch_width = static_cast<int>(std::round(font_size * kSwatchWidthScale));
        const juce::Font font{juce::FontOptions{font_size * kFontScale}};
        float max_text_width = 0.f;
        for (const auto* name : kLegendNames) {
            max_text_width = std::max(max_text_width, juce::GlyphArrangement::getStringWidth(font, name));
        }
        const auto text_width = static_cast<int>(std::ceil(max_text_width)) + 2;
        return 5 * padding + swatch_width + text_width;
    }

    int MatchLegendPanel::getIdealHeight() const {
        const auto font_size = base_.gui.getFontSize();
        if (font_size <= 0.f) {
            return 0;
        }
        const auto padding = getPaddingSize(font_size);
        const auto row_height = static_cast<int>(std::round(font_size * kRowHeightScale));
        return 2 * (padding + padding / 2) + static_cast<int>(kLegendNames.size()) * row_height;
    }

    void MatchLegendPanel::paint(juce::Graphics& g) {
        const auto font_size = base_.gui.getFontSize();
        if (font_size <= 0.f) {
            return;
        }
        const auto padding = getPaddingSize(font_size);
        const auto blur_radius = std::max(1, padding);
        const auto bg_bound = getLocalBounds().reduced(padding).toFloat();
        juce::Path bg_path;
        bg_path.addRoundedRectangle(bg_bound, static_cast<float>(blur_radius));
        const juce::DropShadow bg_shadow{base_.gui.getBackgroundColour().withAlpha(.5f), blur_radius, {0, 0}};
        bg_shadow.drawForPath(g, bg_path);

        const auto row_height = static_cast<int>(std::round(font_size * kRowHeightScale));
        const auto swatch_width = static_cast<int>(std::round(font_size * kSwatchWidthScale));
        const auto thickness = font_size * .2f;

        const std::array<juce::Colour, 3> colours{
            base_.getColourByIdx(zlgui::ColourIdx::kPreColour).withAlpha(.75f),
            base_.getColourByIdx(zlgui::ColourIdx::kSideColour).withAlpha(.75f),
            base_.gui.getTextColour()
        };
        const std::array<float, 3> thicknesses{
            thickness,
            thickness,
            thickness * 1.5f
        };

        auto bound = getLocalBounds().reduced(2 * padding, padding + padding / 2);
        const juce::Font font{juce::FontOptions{font_size * kFontScale}};
        g.setFont(font);

        for (size_t i = 0; i < kLegendNames.size(); ++i) {
            auto row = bound.removeFromTop(row_height);
            const auto swatch_area = row.removeFromLeft(swatch_width).toFloat();
            row.removeFromLeft(padding);

            const auto line_height = thicknesses[i];
            const auto line_bound = swatch_area.withSizeKeepingCentre(swatch_area.getWidth(), line_height);
            g.setColour(colours[i]);
            g.fillRoundedRectangle(line_bound, line_height * .5f);

            g.setColour(base_.gui.getTextColour());
            g.drawText(kLegendNames[i], row, juce::Justification::centredLeft, false);
        }
    }

    void MatchLegendPanel::lookAndFeelChanged() {
        repaint();
    }
}
