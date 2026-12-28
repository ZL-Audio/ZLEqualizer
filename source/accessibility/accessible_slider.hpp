// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "accessible_value.hpp"

namespace zlaccessibility {
    class AccessibleOverlayHost;

    /**
     * support keyboard adjustments, screen reader actions and exact text entry
     * through the same slider and parameter attachment
     */
    class AccessibleSlider final : public juce::Slider,
                                   private juce::TextEditor::Listener,
                                   private juce::ComponentListener {
    public:
        /**
         * @param title the accessible name shared by the slider and its text editor
         * @param format the parameter's display formats, always read at compact precision
         * @param unit_kind the unit for speech and text entry
         */
        AccessibleSlider(const juce::String& title, const zlpanel::value_format::ValueFormat& format,
                         UnitKind unit_kind = UnitKind::kUnitless);

        ~AccessibleSlider() override;

        /**
         * choose where to display the text editor
         * @param host the shared overlay, or nullptr to edit inside the slider
         */
        void setOverlayHost(AccessibleOverlayHost* host);

        /**
         * accept additional input formats before trying the standard unit parser
         * @param parser a function returning a value in slider units or std::nullopt to fall back
         */
        void setCustomStringParser(std::function<std::optional<double>(const std::string&)> parser);

        /**
         * register a callback for edits that change the snapped value
         * @param callback the action to run after the slider notifies its listeners
         */
        void setOnUserEdit(std::function<void()> callback);

        /**
         * ignore non-finite input and send one drag gesture when the snapped value changes
         * @param value the requested value in slider units
         */
        void setValueWithGesture(double value);

        /**
         * @return the current position in the slider's normalised range [0, 1]
         */
        double getNormalisedValue() const;

        /**
         * @return the base arrow key step as a fraction of the range, with a minimum of 0.01
         */
        double getNormalisedStep() const;

        /**
         * move to a normalised position using the slider's range mapping
         * @param target_proportion the requested position, clamped to [0, 1]
         * @param direction_hint the direction to step if snapping keeps the same value, or zero to stay put
         */
        void setNormalisedValueWithGesture(double target_proportion, double direction_hint = 0.0);

        /**
         * estimate the step near the current position for non-linear ranges
         * @return the increment in slider units reported to accessibility clients
         */
        double getAccessibilityStep() const;

        /** @return the current value at compact precision with its unit */
        juce::String getFormattedValue() const;

        /** format a parameter snapshot for a summary before the slider refreshes */
        juce::String formatValue(double value) const;

        /**
         * apply a text edit only while the slider is visible and enabled
         * @param text the proposed value with an optional unit suffix
         * @return true if the input was accepted, even if the value stayed the same
         */
        bool applyValidatedString(const juce::String& text);

        /**
         * select the formatted value for editing and transfer keyboard focus to the editor
         */
        void openTextEditor();

        void resized() override;

        void visibilityChanged() override;

        void parentHierarchyChanged() override;

        void enablementChanged() override;

        /**
         * handle slider adjustments, reset and text entry while leaving host shortcuts available
         * @param key the key press delivered to the slider
         * @return true if the slider handled the key
         */
        bool keyPressed(const juce::KeyPress& key) override;

        /**
         * @return a slider handler with numeric adjustment, formatted speech and text entry on press
         */
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

    private:
        class Handler;

        /**
         * commit the edit before moving focus with Tab or Shift+Tab
         */
        class EditorKeyInterceptor final : public juce::KeyListener {
        public:
            explicit EditorKeyInterceptor(AccessibleSlider& owner);

            bool keyPressed(const juce::KeyPress& key, juce::Component*) override;

        private:
            AccessibleSlider& owner_;
        };

        /**
         * watch the slider's ancestors so a hidden or disabled group cancels overlay editing
         */
        void attachAncestorWatchers();

        void detachAncestorWatchers();

        /**
         * announce the rejected edit and show the retained value in the overlay
         */
        void reportInvalidInput();

        /**
         * search outward through the focus containers for an available control
         */
        void focusAccessibleFallback();

        /**
         * commit the edit and report any error after focus moves
         * @param move_to_next true for Tab, false for Shift+Tab
         */
        void handleEditorTabKey(bool move_to_next);

        /**
         * detach the editor before applying an edit or moving focus
         * @param commit try to apply changed text while the slider is visible and enabled
         * @param restore_focus return focus to the slider if available
         * @param allow_fallback_focus try another control if the editor had focus and the slider cannot take it
         * @param report_rejection true to report invalid input here, false to defer reporting to the caller
         * @return true only if the submitted text was rejected
         */
        bool closeTextEditor(bool commit,
                             bool restore_focus,
                             bool allow_fallback_focus = false,
                             bool report_rejection = true);

        void componentVisibilityChanged(juce::Component&) override;

        void componentEnablementChanged(juce::Component&) override;

        void componentParentHierarchyChanged(juce::Component&) override;

        void textEditorReturnKeyPressed(juce::TextEditor&) override;

        void textEditorEscapeKeyPressed(juce::TextEditor&) override;

        /**
         * commit a changed value without taking focus back from the new control
         */
        void textEditorFocusLost(juce::TextEditor&) override;

        const zlpanel::value_format::ValueFormat format_;
        const UnitKind unit_kind_;
        AccessibleOverlayHost* overlay_host_{nullptr};
        std::function<std::optional<double>(const std::string&)> custom_string_parser_;
        std::function<void()> on_user_edit_;
        juce::String initial_editor_text_;
        std::unique_ptr<juce::TextEditor> editor_;
        EditorKeyInterceptor editor_key_interceptor_;
        std::vector<juce::Component::SafePointer<juce::Component>> watched_ancestors_;
    };
}
