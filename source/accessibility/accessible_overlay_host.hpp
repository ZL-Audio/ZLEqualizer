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

#include <juce_gui_basics/juce_gui_basics.h>

namespace zlgui {
    class UIBase;
}

namespace zlaccessibility {
    /**
     * display focus feedback, temporary messages and the active slider's text editor
     * above the main panel without adding a focus stop
     */
    class AccessibleOverlayHost final : public juce::Component,
                                        private juce::Timer {
    public:
        using TopInset = int (*)(float font_size);

        /**
         * @param base the editor's shared font and colour settings
         * @param top_inset optional mapping from font size to the height reserved above the overlay
         */
        explicit AccessibleOverlayHost(zlgui::UIBase& base, TopInset top_inset = nullptr);

        ~AccessibleOverlayHost() override;

        /**
         * dismiss the status message when the banner changes to a new nonempty label
         * @param text the focused control and its context, or an empty string to clear the banner
         */
        void setFocusBannerText(const juce::String& text);

        /**
         * temporarily replace the focus banner with a status message
         * @param message the text to display, or an empty string to clear it
         * @param duration_ms the time in milliseconds before the message expires
         */
        void showStatusMessage(const juce::String& message, int duration_ms = 2500);

        /**
         * style and position a text editor owned by the active slider
         * @param editor the editor to attach until unmountEditor() is called
         */
        void mountEditor(juce::TextEditor& editor);

        /**
         * detach a text editor before its slider destroys it
         * @param editor the editor previously passed to mountEditor()
         */
        void unmountEditor(juce::TextEditor& editor);

        void resized() override;

        void paint(juce::Graphics& g) override;

        /**
         * @return an ignored container that leaves its active text editor accessible
         */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    private:
        zlgui::UIBase& base_;
        const TopInset top_inset_;
        juce::Component::SafePointer<juce::TextEditor> active_editor_;
        juce::String focus_banner_text_;
        juce::String status_message_;

        void timerCallback() override;

        [[nodiscard]] int getTopInset() const;

        void layoutActiveEditor();
    };
}
