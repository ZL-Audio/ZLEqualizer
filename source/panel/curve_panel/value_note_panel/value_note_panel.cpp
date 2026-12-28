// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#include "value_note_panel.hpp"
#include "../../helper/freq_note.hpp"
#include "../../helper/value_format.hpp"

namespace zlpanel {
    ValueNotePanel::ValueNotePanel(zlgui::UIState& base) :
        base_(base) {
        setInterceptsMouseClicks(false, false);
        setBufferedToImage(true);
    }

    void ValueNotePanel::paint(juce::Graphics& g) {
        auto first_bound = getLocalBounds().toFloat();
        const auto second_bound = first_bound.removeFromBottom(first_bound.getHeight() * .5f);
        if (mode_ == Mode::kNote) {
            first_bound = second_bound;
        }
        g.setGradientFill(gradient_);
        g.fillRect(second_bound);
        g.setColour(base_.gui.getTextColour());
        g.setFont(juce::FontOptions(base_.gui.getFontSize() * 1.25f));
        const auto padding = base_.gui.getFontSize() * .2f;
        g.drawText(first_text_, first_bound.reduced(padding, 0.f), juce::Justification::centredRight);
        if (mode_ != Mode::kNote) {
            g.drawText(second_text_, second_bound.reduced(padding, 0.f), juce::Justification::centredRight);
        }
    }

    void ValueNotePanel::resized() {
        auto bound = getLocalBounds().toFloat();
        const auto second_bound = bound.removeFromBottom(bound.getHeight() * .5f);
        gradient_ = juce::ColourGradient{juce::Colours::transparentBlack, 0.f, second_bound.getY(),
                                         base_.gui.getBackgroundColour(), second_bound.getRight(), second_bound.getY(),
                                         false};
    }

    void ValueNotePanel::setValues(const Mode mode, const double frequency, const float gain, const int note) {
        mode_ = mode;
        frequency_ = frequency;
        gain_ = gain;
        note_ = note;
        updateText();
    }

    void ValueNotePanel::updateText() {
        const auto style = base_.gui.getValueStyle();
        const auto note_text = mode_ != Mode::kFrequencyGain && note_ >= 0
            ? juce::String(freq_note::kNoteNames[static_cast<size_t>(note_ % 12)]) + juce::String(note_ / 12 - 1)
            : juce::String{};
        if (mode_ == Mode::kNote) {
            first_text_ = note_text;
            second_text_.clear();
        } else {
            first_text_ = value_format::kFrequency.get(style)(frequency_);
            second_text_ = mode_ == Mode::kFrequencyNote
                ? note_text : juce::String(value_format::kGain.get(style)(gain_));
        }
        repaint();
    }

    void ValueNotePanel::lookAndFeelChanged() {
        updateText();
    }
}
