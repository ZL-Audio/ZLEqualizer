// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#if defined(ZL_ACCESSIBILITY) && ZL_ACCESSIBILITY

#include "accessible_overlay_host.hpp"

#include <algorithm>

#include "../gui/interface_definitions.hpp"

namespace zlaccessibility {
    AccessibleOverlayHost::AccessibleOverlayHost(zlgui::UIBase& base, const TopInset top_inset) :
        base_(base), top_inset_(top_inset) {
        setInterceptsMouseClicks(false, true);
        setAccessible(true);
        setWantsKeyboardFocus(false);
    }

    AccessibleOverlayHost::~AccessibleOverlayHost() {
        stopTimer();
    }

    void AccessibleOverlayHost::setFocusBannerText(const juce::String& text) {
        if (focus_banner_text_ != text) {
            focus_banner_text_ = text;
            if (status_message_.isNotEmpty() && !text.isEmpty()) {
                status_message_.clear();
                stopTimer();
            }
            repaint();
        }
    }

    void AccessibleOverlayHost::showStatusMessage(const juce::String& message, const int duration_ms) {
        status_message_ = message;
        if (status_message_.isNotEmpty()) {
            startTimer(duration_ms);
        } else {
            stopTimer();
        }
        repaint();
    }

    void AccessibleOverlayHost::mountEditor(juce::TextEditor& editor) {
        status_message_.clear();
        stopTimer();
        active_editor_ = &editor;
        const auto font_size = std::max(12.f, base_.getFontSize() * 1.4f);
        editor.setFont(juce::FontOptions{font_size});
        editor.setColour(juce::TextEditor::backgroundColourId, base_.getBackgroundColour().withAlpha(.95f));
        editor.setColour(juce::TextEditor::textColourId, base_.getTextColour());
        editor.setColour(juce::TextEditor::outlineColourId, base_.getTextColour().withAlpha(.45f));
        editor.setColour(juce::TextEditor::focusedOutlineColourId, base_.getTextColour().withAlpha(.85f));
        editor.setColour(juce::TextEditor::highlightColourId, base_.getTextColour().withAlpha(.25f));
        editor.setColour(juce::TextEditor::highlightedTextColourId, base_.getTextColour());
        editor.setJustification(juce::Justification::centred);
        addAndMakeVisible(editor);
        layoutActiveEditor();
        repaint();
    }

    void AccessibleOverlayHost::unmountEditor(juce::TextEditor& editor) {
        if (active_editor_ == &editor) {
            active_editor_ = nullptr;
        }
        removeChildComponent(&editor);
        repaint();
    }

    void AccessibleOverlayHost::resized() {
        layoutActiveEditor();
    }

    void AccessibleOverlayHost::paint(juce::Graphics& g) {
        if (focus_banner_text_.isEmpty() && status_message_.isEmpty() && active_editor_ == nullptr) {
            return;
        }
        const auto font_size = std::max(11.f, base_.getFontSize() * 1.25f);
        const auto padding = std::max(6, juce::roundToInt(font_size * 0.5f));
        const auto pill_height = std::max(24, juce::roundToInt(font_size * 2.0f));
        const auto label_text = active_editor_ != nullptr
            ? ("Edit " + active_editor_->getTitle())
            : (status_message_.isNotEmpty() ? status_message_ : focus_banner_text_);
        const juce::Font font{juce::FontOptions{font_size}};
        const auto text_w = juce::roundToInt(juce::GlyphArrangement::getStringWidth(font, label_text));
        const auto pill_w = std::min(getWidth() - 2 * padding, text_w + 4 * padding);
        const auto pill_bounds = juce::Rectangle<int>(
            (getWidth() - pill_w) / 2,
            getTopInset() + padding,
            std::max(1, pill_w),
            pill_height).toFloat();

        g.setColour(base_.getBackgroundColour().withAlpha(.92f));
        g.fillRoundedRectangle(pill_bounds, font_size * 0.4f);
        g.setColour(base_.getTextColour().withAlpha(.55f));
        g.drawRoundedRectangle(pill_bounds, font_size * 0.4f, 1.f);
        g.setColour(base_.getTextColour());
        g.setFont(font);
        g.drawFittedText(label_text, pill_bounds.toNearestInt().reduced(padding, 0),
                         juce::Justification::centred, 1);
    }

    std::unique_ptr<juce::AccessibilityHandler> AccessibleOverlayHost::createAccessibilityHandler() {
        return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::ignored);
    }

    void AccessibleOverlayHost::timerCallback() {
        stopTimer();
        status_message_.clear();
        repaint();
    }

    int AccessibleOverlayHost::getTopInset() const {
        return top_inset_ != nullptr ? top_inset_(base_.getFontSize()) : 0;
    }

    void AccessibleOverlayHost::layoutActiveEditor() {
        if (active_editor_ == nullptr || getLocalBounds().isEmpty()) {
            return;
        }
        const auto font_size = std::max(12.f, base_.getFontSize() * 1.4f);
        const auto editor_w = std::min(getWidth() - 24, std::max(160, juce::roundToInt(font_size * 12.f)));
        const auto editor_h = std::max(28, juce::roundToInt(font_size * 2.1f));
        const auto top_y = getTopInset() + std::max(36, juce::roundToInt(font_size * 3.0f));
        active_editor_->setBounds((getWidth() - editor_w) / 2, top_y, editor_w, editor_h);
    }
}

#endif
