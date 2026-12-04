// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <memory>
#include <utility>

#include <juce_graphics/juce_graphics.h>

namespace zlgui {
    class TintedDrawable {
    public:
        using Tint = void (*)(juce::Drawable&, juce::Colour);

        explicit TintedDrawable(std::unique_ptr<juce::Drawable> source, const Tint tint = tintBlack) :
            source_(std::move(source)), tint_(tint) {
        }

        [[nodiscard]] const juce::Drawable* get(const juce::Colour colour) {
            if (source_ != nullptr && (tinted_ == nullptr || colour_ != colour)) {
                auto tinted = source_->createCopy();
                tint_(*tinted, colour);
                tinted_ = std::move(tinted);
                colour_ = colour;
            }
            return tinted_.get();
        }

    private:
        static void tintBlack(juce::Drawable& drawable, const juce::Colour colour) {
            drawable.replaceColour(juce::Colours::black, colour);
        }

        std::unique_ptr<const juce::Drawable> source_;
        Tint tint_;
        std::unique_ptr<juce::Drawable> tinted_;
        juce::Colour colour_;
    };
}
