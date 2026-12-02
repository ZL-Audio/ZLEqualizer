// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../../state/ui_state.hpp"

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../gui/gui.hpp"

namespace zlpanel {
    class CreditPanel final : public juce::Component {
    public:
        explicit CreditPanel(zlgui::UIState& base);

        void paint(juce::Graphics& g) override;

        int getIdealHeight() const;

    private:
        zlgui::UIState& base_;

        static constexpr auto kText =
            u8"ZL Equalizer is Free and Open-source. ZL Equalizer is licensed under AGPLv3, except for the logo of ZL Audio and the logo of ZL Equalizer. You can obtain the corresponding source code at https://github.com/ZL-Audio/ZLEqualizer or https://gitee.com/ZL-Audio/ZLEqualizer.\n\n"
            "Copyright (c) 2023-2026 [zsliu98](https://github.com/zsliu98)\n\n"
            "JUCE framework from [JUCE](https://github.com/juce-framework/JUCE)\n\n"
            "JUCE template from [pamplejuce](https://github.com/sudara/pamplejuce)\n\n"
            "[Highway](https://github.com/google/highway) by [Google](https://github.com/google)\n\n"
            "[Material Symbols](https://github.com/google/material-design-icons) by [Google](https://github.com/google)\n\n"
            "[inter](https://github.com/rsms/inter) by [The Inter Project Authors](https://github.com/rsms/inter)\n\n"
            "Darabundit, Champ C., and Jonathan S. Abel. Conformal Maps for the Discretization of Analog Filters Near the Nyquist Limit. DAFx. (2021).\n\n"
            "Yuriy Ivantsov. On the ideal bilinear and biquadratic digital filter. (2025).\n\n"
            "Tom\u00e1s Oliveira e Silva. Rational Orthonormal Functions on the Unit Circle and on the Imaginary Axis, with Applications in System Identification. (1999).\n\n"
            "Martin Vicanek. Matched One-Pole Digital Shelving Filters. (2019).\n\n"
            "Martin Vicanek. Matched Second Order Digital Filters. (2016).\n\n"
            "Nigel Redmon. Cascading filters. (2016).\n\n"
            "Aaron Wishnick. Time-Varying Filters for Musical Applications. DAFx. (2014).\n\n"
            "Cleve Moler. Makima Piecewise Cubic Interpolation. MathWorks Blogs. (2019).";

        [[nodiscard]] juce::TextLayout getTipTextLayout(const juce::String& text,
                                                        const float w, const float h) const {
            juce::AttributedString s;
            s.setJustification(juce::Justification::topLeft);
            s.append(text, juce::FontOptions(base_.gui.getFontSize() * 1.5f), base_.gui.getTextColour());
            juce::TextLayout tl;
            tl.createLayout(s, w, h);
            return tl;
        }
    };
}
