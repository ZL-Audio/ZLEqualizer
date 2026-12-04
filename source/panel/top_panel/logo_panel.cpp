// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "logo_panel.hpp"
#include "BinaryData.h"

namespace zlpanel {
    namespace {
        void tintLogo(juce::Drawable& logo, const juce::Colour colour) {
            logo.replaceColour(juce::Colours::black, colour);
            logo.replaceColour(juce::Colour::fromRGBA(0, 0, 0, 127), colour.withMultipliedAlpha(.5f));
            logo.replaceColour(juce::Colour::fromRGBA(0, 0, 0, 63), colour.withMultipliedAlpha(.25f));
            logo.replaceColour(juce::Colour::fromRGBA(0, 0, 0, 191), colour.withMultipliedAlpha(.75f));
        }
    }

    LogoPanel::LogoPanel(PluginProcessor&, zlgui::UIState& base,
                         const multilingual::TooltipHelper& tooltip_helper) :
        base_(base),
        brand_drawable_(juce::Drawable::createFromImageData(BinaryData::zlaudio_svg, BinaryData::zlaudio_svgSize)),
        logo_drawable_(juce::Drawable::createFromImageData(BinaryData::logo_svg, BinaryData::logo_svgSize), tintLogo) {
        juce::ignoreUnused(tooltip_helper);
        setAlpha(.5f);

        SettableTooltipClient::setTooltip(tooltip_helper.getToolTipText(multilingual::kPluginLogo));
    }

    void LogoPanel::paint(juce::Graphics& g) {
        const auto colour = base_.gui.getTextColour();
        const auto padding = getPaddingSize(base_.gui.getFontSize());

        auto bound = getLocalBounds();

        const auto bound1 = bound.removeFromLeft(bound.getHeight()).toFloat();
        if (const auto* brand = brand_drawable_.get(colour)) {
            brand->drawWithin(g, bound1, juce::RectanglePlacement::centred, 1.f);
        }

        bound.removeFromLeft(padding);
        const auto bound2 = bound.removeFromLeft(bound.getHeight()).toFloat();
        if (const auto* logo = logo_drawable_.get(colour)) {
            logo->drawWithin(g, bound2, juce::RectanglePlacement::centred, 1.f);
        }
    }

    void LogoPanel::mouseEnter(const juce::MouseEvent&) {
        setAlpha(.75f);
    }

    void LogoPanel::mouseExit(const juce::MouseEvent&) {
        setAlpha(.5f);
    }

    void LogoPanel::mouseDown(const juce::MouseEvent&) {
        const auto panel_open = static_cast<float>(base_.getPanelProperty(zlgui::kUISettingPanel));
        base_.setPanelProperty(zlgui::kUISettingPanel, panel_open < .5f ? 1.f : 0.f);
    }
}
